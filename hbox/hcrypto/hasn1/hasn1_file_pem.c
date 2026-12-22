/***************************************************************
 * Name:      hasn1_file_pem.c
 * Purpose:   实现hasn1_file_pem接口(PEM/Base64/二进制流式编解码)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hasn1_file_pem.h"
#include "hasn1_ber.h"
#include "../hbase64.h"
#include "../hpkcs12.h"
#include "../haes.h"
#include "../hdes.h"
#include "../hmd5.h"
#include "../hsecurezero.h"
#include "../../hdefaults.h"

#define HASN1_FILE_PEM_BEGIN_PREFIX             "-----BEGIN "
#define HASN1_FILE_PEM_END_PREFIX               "-----END "
#define HASN1_FILE_PEM_TAIL                     "-----"
#define HASN1_FILE_PEM_BEGIN_PREFIX_LENGTH      (sizeof(HASN1_FILE_PEM_BEGIN_PREFIX)-1)
#define HASN1_FILE_PEM_END_PREFIX_LENGTH        (sizeof(HASN1_FILE_PEM_END_PREFIX)-1)
#define HASN1_FILE_PEM_TAIL_LENGTH              (sizeof(HASN1_FILE_PEM_TAIL)-1)
#define HASN1_FILE_PEM_LABEL_LINE_MAX_LENGTH    (HASN1_FILE_PEM_LABEL_MAX_LENGTH+HASN1_FILE_PEM_BEGIN_PREFIX_LENGTH+HASN1_FILE_PEM_TAIL_LENGTH+2)

typedef enum
{
    HASN1_FILE_PEM_STATE_AUTO                   = 0,
    HASN1_FILE_PEM_STATE_BINARY                 = 1,
    HASN1_FILE_PEM_STATE_SCAN                   = 2,
    HASN1_FILE_PEM_STATE_MAYBE_HEADER           = 3,
    HASN1_FILE_PEM_STATE_HEADER                 = 4,
    HASN1_FILE_PEM_STATE_DATA                   = 5,
    HASN1_FILE_PEM_STATE_DONE                   = 6
}   hasn1_file_pem_state_t;

static bool hasn1_file_pem_is_space(uint8_t c)
{
    return (c == ' ') || (c == '\t') || (c == '\r') || (c == '\n');
}

static bool hasn1_file_pem_is_base64(uint8_t c)
{
    return ((c >= 'A') && (c <= 'Z'))
           || ((c >= 'a') && (c <= 'z'))
           || ((c >= '0') && (c <= '9'))
           || (c == '+')
           || (c == '/');
}

static bool hasn1_file_pem_has_prefix(const char *data,size_t length,const char *prefix)
{
    size_t prefix_length = strlen(prefix);
    return (length >= prefix_length) && (memcmp(data,prefix,prefix_length) == 0);
}

static bool hasn1_file_pem_has_suffix(const char *data,size_t length,const char *suffix)
{
    size_t suffix_length = strlen(suffix);
    return (length >= suffix_length) && (memcmp(data+length-suffix_length,suffix,suffix_length) == 0);
}

static bool hasn1_file_pem_decode_emit(hasn1_file_pem_decode_context_t *decoder,hasn1_file_pem_event_t event,const uint8_t *data,size_t length)
{
    if(decoder->callback == NULL)
    {
        return true;
    }
    if(!decoder->callback(decoder->usr,event,(decoder->label[0] != '\0')?decoder->label:NULL,data,length))
    {
        decoder->flags.error = true;
        return false;
    }
    return true;
}

static bool hasn1_file_pem_decode_flush_output(hasn1_file_pem_decode_context_t *decoder)
{
    if(decoder->output_length == 0)
    {
        return true;
    }
    bool ret = hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_DATA,decoder->output,decoder->output_length);
    decoder->output_length = 0;
    return ret;
}

static bool hasn1_file_pem_decode_append_output(hasn1_file_pem_decode_context_t *decoder,const uint8_t *data,size_t length)
{
    decoder->block_data_length += length;
    while(length > 0)
    {
        size_t space = sizeof(decoder->output) - decoder->output_length;
        if(space == 0)
        {
            if(!hasn1_file_pem_decode_flush_output(decoder))
            {
                return false;
            }
            space = sizeof(decoder->output);
        }
        size_t copy_length = (length < space)?length:space;
        memcpy(&decoder->output[decoder->output_length],data,copy_length);
        decoder->output_length += copy_length;
        data += copy_length;
        length -= copy_length;
    }
    return true;
}

static bool hasn1_file_pem_decode_group(hasn1_file_pem_decode_context_t *decoder)
{
    if(decoder->group_length < 4)
    {
        return true;
    }

    if((decoder->group[0] == '=') || (decoder->group[1] == '=') || ((decoder->group[2] == '=') && (decoder->group[3] != '=')))
    {
        decoder->flags.error = true;
        return false;
    }

    bool padded = (decoder->group[2] == '=') || (decoder->group[3] == '=');
    uint8_t value[3] = {0};
    size_t value_length = hbase64_decode(value,sizeof(value),decoder->group,sizeof(decoder->group));
    decoder->group_length = 0;
    if(value_length > 0)
    {
        if(!hasn1_file_pem_decode_append_output(decoder,value,value_length))
        {
            return false;
        }
    }
    if(padded)
    {
        decoder->flags.group_padded = true;
    }
    return true;
}

static bool hasn1_file_pem_decode_data_char(hasn1_file_pem_decode_context_t *decoder,uint8_t c)
{
    if(hasn1_file_pem_is_space(c))
    {
        return true;
    }
    if(decoder->flags.group_padded)
    {
        /*
         * Base64填充之后除空白字符外不应再有数据。
         */
        decoder->flags.error = true;
        return false;
    }
    if(c == '=')
    {
        if(decoder->group_length < 2)
        {
            decoder->flags.error = true;
            return false;
        }
    }
    else if(!hasn1_file_pem_is_base64(c))
    {
        decoder->flags.error = true;
        return false;
    }
    decoder->group[decoder->group_length++] = (char)c;
    if(decoder->group_length == sizeof(decoder->group))
    {
        return hasn1_file_pem_decode_group(decoder);
    }
    return true;
}

static bool hasn1_file_pem_decode_data_line(hasn1_file_pem_decode_context_t *decoder,const char *line,size_t line_length)
{
    for(size_t i = 0; i < line_length; i++)
    {
        if(!hasn1_file_pem_decode_data_char(decoder,(uint8_t)line[i]))
        {
            return false;
        }
    }
    return true;
}

static bool hasn1_file_pem_decode_begin(hasn1_file_pem_decode_context_t *decoder)
{
    if(decoder->flags.block_open)
    {
        return true;
    }
    decoder->flags.block_open = true;
    decoder->label[0] = '\0';
    decoder->label_length = 0;
    decoder->group_length = 0;
    decoder->flags.group_padded = false;
    decoder->block_data_length = 0;
    return hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_BEGIN,NULL,0);
}

static bool hasn1_file_pem_decode_end(hasn1_file_pem_decode_context_t *decoder)
{
    if(decoder->group_length != 0)
    {
        decoder->flags.error = true;
        return false;
    }
    if(decoder->block_data_length == 0)
    {
        /*
         * 空数据块视为错误。
         */
        decoder->flags.error = true;
        return false;
    }
    if(!hasn1_file_pem_decode_flush_output(decoder))
    {
        return false;
    }
    if(!hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_END,NULL,0))
    {
        return false;
    }
    decoder->flags.block_open = false;
    decoder->flags.group_padded = false;
    decoder->label[0] = '\0';
    decoder->label_length = 0;
    if(decoder->mode == HASN1_FILE_PEM_MODE_PEM)
    {
        decoder->state = HASN1_FILE_PEM_STATE_SCAN;
    }
    else
    {
        decoder->state = HASN1_FILE_PEM_STATE_DONE;
    }
    return true;
}

static bool hasn1_file_pem_decode_process_line(hasn1_file_pem_decode_context_t *decoder)
{
    char *line = decoder->line;
    size_t line_length = decoder->line_length;

    /*
     * 去除行尾空白，兼容CRLF及行尾空格。
     */
    while((line_length > 0) && ((line[line_length-1] == ' ') || (line[line_length-1] == '\t') || (line[line_length-1] == '\r')))
    {
        line_length--;
    }

    if(decoder->flags.first_line)
    {
        /*
         * 去除UTF-8 BOM。
         */
        const uint8_t utf8_bom[3] = {0xEF,0xBB,0xBF};
        if((line_length >= sizeof(utf8_bom)) && (memcmp(line,utf8_bom,sizeof(utf8_bom)) == 0))
        {
            line_length -= sizeof(utf8_bom);
            memmove(line,line+sizeof(utf8_bom),line_length);
        }
        decoder->flags.first_line = false;
    }

    switch(decoder->state)
    {
    case HASN1_FILE_PEM_STATE_SCAN:
    {
        if((line_length >= (HASN1_FILE_PEM_BEGIN_PREFIX_LENGTH+HASN1_FILE_PEM_TAIL_LENGTH+1))
                && hasn1_file_pem_has_prefix(line,line_length,HASN1_FILE_PEM_BEGIN_PREFIX)
                && hasn1_file_pem_has_suffix(line,line_length,HASN1_FILE_PEM_TAIL))
        {
            size_t label_length = line_length-HASN1_FILE_PEM_BEGIN_PREFIX_LENGTH-HASN1_FILE_PEM_TAIL_LENGTH;
            if(label_length > HASN1_FILE_PEM_LABEL_MAX_LENGTH)
            {
                decoder->flags.error = true;
                return false;
            }
            memcpy(decoder->label,line+HASN1_FILE_PEM_BEGIN_PREFIX_LENGTH,label_length);
            decoder->label[label_length] = '\0';
            decoder->label_length = label_length;
            decoder->flags.block_open = true;
            decoder->group_length = 0;
            decoder->flags.group_padded = false;
            decoder->output_length = 0;
            decoder->block_data_length = 0;
            decoder->flags.saw_block = true;
            decoder->state = HASN1_FILE_PEM_STATE_MAYBE_HEADER;
            if(!hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_BEGIN,NULL,0))
            {
                return false;
            }
        }
    }
    break;
    case HASN1_FILE_PEM_STATE_MAYBE_HEADER:
    {
        if(line_length == 0)
        {
            decoder->state = HASN1_FILE_PEM_STATE_DATA;
        }
        else if(memchr(line,':',line_length) != NULL)
        {
            decoder->state = HASN1_FILE_PEM_STATE_HEADER;
            return hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_HEADER,(const uint8_t *)line,line_length);
        }
        else
        {
            decoder->state = HASN1_FILE_PEM_STATE_DATA;
            return hasn1_file_pem_decode_data_line(decoder,line,line_length);
        }
    }
    break;
    case HASN1_FILE_PEM_STATE_HEADER:
    {
        if(line_length == 0)
        {
            decoder->state = HASN1_FILE_PEM_STATE_DATA;
        }
        else
        {
            return hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_HEADER,(const uint8_t *)line,line_length);
        }
    }
    break;
    case HASN1_FILE_PEM_STATE_DATA:
    {
        if(hasn1_file_pem_has_prefix(line,line_length,HASN1_FILE_PEM_END_PREFIX))
        {
            if(!hasn1_file_pem_has_suffix(line,line_length,HASN1_FILE_PEM_TAIL))
            {
                decoder->flags.error = true;
                return false;
            }
            size_t label_length = line_length-HASN1_FILE_PEM_END_PREFIX_LENGTH-HASN1_FILE_PEM_TAIL_LENGTH;
            if((label_length != decoder->label_length)
                    || (memcmp(line+HASN1_FILE_PEM_END_PREFIX_LENGTH,decoder->label,label_length) != 0))
            {
                decoder->flags.error = true;
                return false;
            }
            return hasn1_file_pem_decode_end(decoder);
        }
        if(!decoder->flags.block_open)
        {
            /*
             * 无装甲Base64模式。
             */
            if(!hasn1_file_pem_decode_begin(decoder))
            {
                return false;
            }
        }
        return hasn1_file_pem_decode_data_line(decoder,line,line_length);
    }
    break;
    case HASN1_FILE_PEM_STATE_DONE:
    {
        /*
         * 无装甲Base64模式在数据结束后忽略后续内容。
         */
    }
    break;
    default:
        break;
    }

    return true;
}

static bool hasn1_file_pem_decode_binary_begin(hasn1_file_pem_decode_context_t *decoder)
{
    if(decoder->flags.block_open)
    {
        return true;
    }
    decoder->flags.block_open = true;
    decoder->label[0] = '\0';
    decoder->label_length = 0;
    return hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_BEGIN,NULL,0);
}

static bool hasn1_file_pem_decode_auto(hasn1_file_pem_decode_context_t *decoder,const uint8_t *data,size_t length)
{
    size_t index = 0;
    while(index < length)
    {
        if(!hasn1_file_pem_is_space(data[index]))
        {
            break;
        }
        if(decoder->auto_length >= sizeof(decoder->auto_buffer))
        {
            break;
        }
        decoder->auto_buffer[decoder->auto_length++] = data[index++];
    }

    if(index >= length)
    {
        return true;
    }

    if(data[index] == '-')
    {
        /*
         * 识别为PEM装甲文本，PEM之前允许存在空白字符。
         */
        decoder->mode = HASN1_FILE_PEM_MODE_PEM;
        decoder->state = HASN1_FILE_PEM_STATE_SCAN;
        decoder->auto_length = 0;
        return hasn1_file_pem_decode_update(decoder,data+index,length-index);
    }

    /*
     * 识别为二进制数据。
     */
    decoder->mode = HASN1_FILE_PEM_MODE_BINARY;
    decoder->state = HASN1_FILE_PEM_STATE_BINARY;
    if(!hasn1_file_pem_decode_binary_begin(decoder))
    {
        return false;
    }
    if(decoder->auto_length > 0)
    {
        if(!hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_DATA,decoder->auto_buffer,decoder->auto_length))
        {
            return false;
        }
    }
    decoder->auto_length = 0;
    if(index < length)
    {
        return hasn1_file_pem_decode_update(decoder,data+index,length-index);
    }
    return true;
}

void hasn1_file_pem_decode_init(hasn1_file_pem_decode_context_t *decoder,hasn1_file_pem_mode_t mode,hasn1_file_pem_callback_t callback,void *usr)
{
    if(decoder == NULL)
    {
        return;
    }
    memset(decoder,0,sizeof(*decoder));
    decoder->requested_mode = mode;
    decoder->mode = mode;
    decoder->callback = callback;
    decoder->usr = usr;
    decoder->flags.first_line = true;
    switch(mode)
    {
    case HASN1_FILE_PEM_MODE_BINARY:
    {
        decoder->state = HASN1_FILE_PEM_STATE_BINARY;
    }
    break;
    case HASN1_FILE_PEM_MODE_BASE64:
    {
        decoder->state = HASN1_FILE_PEM_STATE_DATA;
    }
    break;
    case HASN1_FILE_PEM_MODE_PEM:
    {
        decoder->state = HASN1_FILE_PEM_STATE_SCAN;
    }
    break;
    case HASN1_FILE_PEM_MODE_AUTO:
    default:
    {
        decoder->mode = HASN1_FILE_PEM_MODE_AUTO;
        decoder->state = HASN1_FILE_PEM_STATE_AUTO;
    }
    break;
    }
}

bool hasn1_file_pem_decode_update(hasn1_file_pem_decode_context_t *decoder,const uint8_t *data,size_t length)
{
    if(decoder == NULL)
    {
        return false;
    }
    if(decoder->flags.error)
    {
        return false;
    }
    if(length == 0)
    {
        return true;
    }
    if(data == NULL)
    {
        decoder->flags.error = true;
        return false;
    }

    if(decoder->mode == HASN1_FILE_PEM_MODE_AUTO)
    {
        return hasn1_file_pem_decode_auto(decoder,data,length);
    }

    if(decoder->mode == HASN1_FILE_PEM_MODE_BINARY)
    {
        if(!hasn1_file_pem_decode_binary_begin(decoder))
        {
            return false;
        }
        return hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_DATA,data,length);
    }

    for(size_t i = 0; i < length; i++)
    {
        uint8_t c = data[i];
        if(c == '\n')
        {
            if(!hasn1_file_pem_decode_process_line(decoder))
            {
                return false;
            }
            decoder->line_length = 0;
        }
        else
        {
            if(decoder->line_length >= HASN1_FILE_PEM_LINE_MAX_LENGTH)
            {
                decoder->flags.error = true;
                return false;
            }
            decoder->line[decoder->line_length++] = (char)c;
        }
    }
    return true;
}

bool hasn1_file_pem_decode_finish(hasn1_file_pem_decode_context_t *decoder)
{
    if(decoder == NULL)
    {
        return false;
    }
    if(decoder->flags.error)
    {
        return false;
    }

    if(decoder->mode == HASN1_FILE_PEM_MODE_AUTO)
    {
        return true;
    }

    if(decoder->mode == HASN1_FILE_PEM_MODE_BINARY)
    {
        if(decoder->flags.block_open)
        {
            bool ret = hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_END,NULL,0);
            decoder->flags.block_open = false;
            return ret;
        }
        return true;
    }

    if(decoder->line_length > 0)
    {
        if(!hasn1_file_pem_decode_process_line(decoder))
        {
            return false;
        }
        decoder->line_length = 0;
    }

    if(decoder->mode == HASN1_FILE_PEM_MODE_PEM)
    {
        /*
         * PEM模式必须至少包含一个完整数据块。
         */
        if((!decoder->flags.saw_block) || decoder->flags.block_open)
        {
            decoder->flags.error = true;
            return false;
        }
        return true;
    }

    /*
     * 无装甲Base64模式。
     */
    if(decoder->group_length != 0)
    {
        decoder->flags.error = true;
        return false;
    }
    if(!hasn1_file_pem_decode_flush_output(decoder))
    {
        return false;
    }
    if(decoder->flags.block_open)
    {
        bool ret = hasn1_file_pem_decode_emit(decoder,HASN1_FILE_PEM_EVENT_END,NULL,0);
        decoder->flags.block_open = false;
        return ret;
    }
    return true;
}

static bool hasn1_file_pem_encode_emit(hasn1_file_pem_encode_context_t *encoder,hasn1_file_pem_event_t event,const uint8_t *data,size_t length)
{
    if(encoder->callback == NULL)
    {
        return true;
    }
    if(!encoder->callback(encoder->usr,event,(encoder->label[0] != '\0')?encoder->label:NULL,data,length))
    {
        encoder->flags.error = true;
        return false;
    }
    return true;
}

static bool hasn1_file_pem_encode_start(hasn1_file_pem_encode_context_t *encoder)
{
    if(encoder->flags.started)
    {
        return true;
    }
    encoder->flags.started = true;

    if(encoder->label[0] == '\0')
    {
        /*
         * 无装甲Base64模式。
         */
        return hasn1_file_pem_encode_emit(encoder,HASN1_FILE_PEM_EVENT_BEGIN,NULL,0);
    }

    char line[HASN1_FILE_PEM_LABEL_LINE_MAX_LENGTH] = {0};
    size_t offset = 0;
    memcpy(&line[offset],HASN1_FILE_PEM_BEGIN_PREFIX,HASN1_FILE_PEM_BEGIN_PREFIX_LENGTH);
    offset += HASN1_FILE_PEM_BEGIN_PREFIX_LENGTH;
    size_t label_length = strlen(encoder->label);
    memcpy(&line[offset],encoder->label,label_length);
    offset += label_length;
    memcpy(&line[offset],HASN1_FILE_PEM_TAIL,HASN1_FILE_PEM_TAIL_LENGTH);
    offset += HASN1_FILE_PEM_TAIL_LENGTH;
    line[offset++] = '\n';

    if(!hasn1_file_pem_encode_emit(encoder,HASN1_FILE_PEM_EVENT_BEGIN,(const uint8_t *)line,offset))
    {
        return false;
    }

    if((encoder->header != NULL) && (encoder->header[0] != '\0'))
    {
        size_t header_length = strlen(encoder->header);
        if(!hasn1_file_pem_encode_emit(encoder,HASN1_FILE_PEM_EVENT_DATA,(const uint8_t *)encoder->header,header_length))
        {
            return false;
        }
        if(!hasn1_file_pem_encode_emit(encoder,HASN1_FILE_PEM_EVENT_DATA,(const uint8_t *)"\n",1))
        {
            return false;
        }
    }

    return true;
}

static bool hasn1_file_pem_encode_flush_pending(hasn1_file_pem_encode_context_t *encoder)
{
    if(encoder->pending_length == 0)
    {
        return true;
    }
    char line[HASN1_FILE_PEM_LINE_LENGTH+1];
    size_t line_length = hbase64_encode(line,sizeof(line),encoder->pending,encoder->pending_length);
    if(line_length == 0)
    {
        hsecure_zero(line,sizeof(line));
        encoder->flags.error = true;
        return false;
    }
    line[line_length++] = '\n';
    bool ret = hasn1_file_pem_encode_emit(encoder,HASN1_FILE_PEM_EVENT_DATA,(const uint8_t *)line,line_length);
    hsecure_zero(line,sizeof(line));
    encoder->pending_length = 0;
    return ret;
}

void hasn1_file_pem_encode_init(hasn1_file_pem_encode_context_t *encoder,const char *label,const char *header,hasn1_file_pem_callback_t callback,void *usr)
{
    if(encoder == NULL)
    {
        return;
    }
    memset(encoder,0,sizeof(*encoder));
    encoder->callback = callback;
    encoder->usr = usr;
    encoder->header = header;
    if((label != NULL) && (label[0] != '\0'))
    {
        size_t label_length = strlen(label);
        if(label_length > HASN1_FILE_PEM_LABEL_MAX_LENGTH)
        {
            encoder->flags.error = true;
            return;
        }
        memcpy(encoder->label,label,label_length);
        encoder->label[label_length] = '\0';
    }
}

bool hasn1_file_pem_encode_update(hasn1_file_pem_encode_context_t *encoder,const uint8_t *data,size_t length)
{
    if((encoder == NULL) || encoder->flags.finished || encoder->flags.error)
    {
        return false;
    }
    if(length == 0)
    {
        return true;
    }
    if(data == NULL)
    {
        encoder->flags.error = true;
        return false;
    }

    if(!hasn1_file_pem_encode_start(encoder))
    {
        return false;
    }

    while(length > 0)
    {
        size_t space = sizeof(encoder->pending) - encoder->pending_length;
        size_t copy_length = (length < space)?length:space;
        memcpy(&encoder->pending[encoder->pending_length],data,copy_length);
        encoder->pending_length += copy_length;
        data += copy_length;
        length -= copy_length;
        if(encoder->pending_length == sizeof(encoder->pending))
        {
            if(!hasn1_file_pem_encode_flush_pending(encoder))
            {
                return false;
            }
        }
    }
    return true;
}

bool hasn1_file_pem_encode_finish(hasn1_file_pem_encode_context_t *encoder)
{
    if((encoder == NULL) || encoder->flags.error)
    {
        return false;
    }
    if(encoder->flags.finished)
    {
        return true;
    }

    if(!hasn1_file_pem_encode_start(encoder))
    {
        return false;
    }
    if(!hasn1_file_pem_encode_flush_pending(encoder))
    {
        return false;
    }

    if(encoder->label[0] == '\0')
    {
        encoder->flags.finished = true;
        return hasn1_file_pem_encode_emit(encoder,HASN1_FILE_PEM_EVENT_END,NULL,0);
    }

    char line[HASN1_FILE_PEM_LABEL_LINE_MAX_LENGTH] = {0};
    size_t offset = 0;
    memcpy(&line[offset],HASN1_FILE_PEM_END_PREFIX,HASN1_FILE_PEM_END_PREFIX_LENGTH);
    offset += HASN1_FILE_PEM_END_PREFIX_LENGTH;
    size_t label_length = strlen(encoder->label);
    memcpy(&line[offset],encoder->label,label_length);
    offset += label_length;
    memcpy(&line[offset],HASN1_FILE_PEM_TAIL,HASN1_FILE_PEM_TAIL_LENGTH);
    offset += HASN1_FILE_PEM_TAIL_LENGTH;
    line[offset++] = '\n';

    encoder->flags.finished = true;
    return hasn1_file_pem_encode_emit(encoder,HASN1_FILE_PEM_EVENT_END,(const uint8_t *)line,offset);
}

typedef struct
{
    const uint8_t *data;
    size_t length;
} hasn1_file_pem_cursor_t;

typedef struct
{
    hasn1_ber_type_t type;
    const uint8_t *raw;
    size_t length;
    const uint8_t *value;
    size_t value_length;
} hasn1_file_pem_tlv_t;

typedef struct
{
    hasn1_file_pem_object_t *object;
    hasn1_file_pem_field_callback_t callback;
    void *usr;
} hasn1_file_pem_parse_context_t;

static bool hasn1_file_pem_cursor_next(hasn1_file_pem_cursor_t *cursor,hasn1_file_pem_tlv_t *tlv)
{
    if(cursor->length == 0)
    {
        return false;
    }

    size_t type_length = hasn1_ber_type_get(&tlv->type,cursor->data,cursor->length);
    if((type_length == 0) || (type_length >= cursor->length))
    {
        return false;
    }
    if(cursor->data[type_length] == 0x80)
    {
        /* 仅支持DER定长编码 */
        return false;
    }

    hasn1_ber_length_t ber_length;
    size_t length_length = hasn1_ber_length_get(&ber_length,cursor->data,cursor->length);
    if(length_length == 0)
    {
        return false;
    }

    size_t header_length = type_length+length_length;
    if(header_length > cursor->length)
    {
        return false;
    }

    hasn1_ber_value_t value;
    size_t value_length = hasn1_ber_value_get(&value,cursor->data,cursor->length);
    if((value_length == 0) && (ber_length.length != 0))
    {
        return false;
    }

    tlv->raw = cursor->data;
    tlv->value = cursor->data+header_length;
    tlv->value_length = (size_t)ber_length.length;
    tlv->length = (value_length > 0)?(header_length+value_length):header_length;

    cursor->data += tlv->length;
    cursor->length -= tlv->length;
    return true;
}

static bool hasn1_file_pem_tlv_is_constructed(const hasn1_file_pem_tlv_t *tlv)
{
    return hasn1_ber_type_p_c_get(&tlv->type) == HASN1_BER_TYPE_CONSTRUCTED;
}

static bool hasn1_file_pem_tlv_is_universal(const hasn1_file_pem_tlv_t *tlv,uint64_t tag)
{
    return (hasn1_ber_type_class_get(&tlv->type) == HASN1_BER_TYPE_CLASS_UNIVERSAL) && (hasn1_ber_type_tag_get(&tlv->type) == tag);
}

static bool hasn1_file_pem_tlv_is_context(const hasn1_file_pem_tlv_t *tlv,uint64_t tag)
{
    return (hasn1_ber_type_class_get(&tlv->type) == HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC) && (hasn1_ber_type_tag_get(&tlv->type) == tag);
}

static bool hasn1_file_pem_tlv_enter_sequence(const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_cursor_t *cursor)
{
    if(!hasn1_file_pem_tlv_is_constructed(tlv) || !hasn1_file_pem_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    cursor->data = tlv->value;
    cursor->length = tlv->value_length;
    return true;
}

static void hasn1_file_pem_slice_set(hasn1_file_pem_slice_t *slice,const hasn1_file_pem_tlv_t *tlv)
{
    if((slice != NULL) && (tlv != NULL))
    {
        slice->data = tlv->raw;
        slice->length = tlv->length;
    }
}

static bool hasn1_file_pem_parse_emit(hasn1_file_pem_parse_context_t *context,hasn1_file_pem_field_t field,const hasn1_file_pem_tlv_t *tlv)
{
    if((context->callback == NULL) || (tlv == NULL) || (tlv->length == 0))
    {
        return true;
    }
    hasn1_file_pem_slice_t value;
    value.data = tlv->raw;
    value.length = tlv->length;
    return context->callback(context->usr,context->object->type,context->object->label,field,&value);
}

static bool hasn1_file_pem_parse_emit_slice(hasn1_file_pem_parse_context_t *context,hasn1_file_pem_field_t field,const hasn1_file_pem_slice_t *slice)
{
    if((context->callback == NULL) || (slice == NULL) || (slice->data == NULL) || (slice->length == 0))
    {
        return true;
    }
    return context->callback(context->usr,context->object->type,context->object->label,field,slice);
}

static bool hasn1_file_pem_oid_is(const hasn1_file_pem_tlv_t *oid,const uint8_t *value,size_t value_length)
{
    return (oid->value_length == value_length) && (memcmp(oid->value,value,value_length) == 0);
}

static hasn1_file_pem_pkey_algorithm_t hasn1_file_pem_algorithm_type_get(const hasn1_file_pem_tlv_t *algorithm)
{
    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t oid;
    if(!hasn1_file_pem_tlv_enter_sequence(algorithm,&cursor))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_UNKNOWN;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&oid) || !hasn1_file_pem_tlv_is_universal(&oid,HASN1_BER_TYPE_TAG_IDENTIFIER))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_UNKNOWN;
    }

    static const uint8_t rsa_oid[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
    static const uint8_t rsa_pss_oid[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0A};
    static const uint8_t dsa_oid[] = {0x2A,0x86,0x48,0xCE,0x38,0x04,0x01};
    static const uint8_t ec_oid[] = {0x2A,0x86,0x48,0xCE,0x3D,0x02,0x01};
    static const uint8_t dh_oid[] = {0x2A,0x86,0x48,0xCE,0x3E,0x02,0x01};
    static const uint8_t dh_key_agreement_oid[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x03,0x01};
    static const uint8_t ed25519_oid[] = {0x2B,0x65,0x70};
    static const uint8_t ed448_oid[] = {0x2B,0x65,0x71};
    static const uint8_t x25519_oid[] = {0x2B,0x65,0x6E};
    static const uint8_t x448_oid[] = {0x2B,0x65,0x6F};
    static const uint8_t sm2_oid[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x82,0x2D};
    static const uint8_t pq_oid_prefix[] = {0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03};
    static const uint8_t gost2012_256_oid[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x01};
    static const uint8_t gost2012_512_oid[] = {0x2A,0x85,0x03,0x07,0x01,0x01,0x01,0x02};

    if(hasn1_file_pem_oid_is(&oid,rsa_oid,sizeof(rsa_oid)) || hasn1_file_pem_oid_is(&oid,rsa_pss_oid,sizeof(rsa_pss_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_RSA;
    }
    if(hasn1_file_pem_oid_is(&oid,dsa_oid,sizeof(dsa_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_DSA;
    }
    if(hasn1_file_pem_oid_is(&oid,ec_oid,sizeof(ec_oid)))
    {
        hasn1_file_pem_tlv_t parameters;
        if(hasn1_file_pem_cursor_next(&cursor,&parameters)
                && hasn1_file_pem_tlv_is_universal(&parameters,HASN1_BER_TYPE_TAG_IDENTIFIER)
                && hasn1_file_pem_oid_is(&parameters,sm2_oid,sizeof(sm2_oid)))
        {
            return HASN1_FILE_PEM_PKEY_ALGORITHM_SM2;
        }
        return HASN1_FILE_PEM_PKEY_ALGORITHM_EC;
    }
    if(hasn1_file_pem_oid_is(&oid,dh_oid,sizeof(dh_oid)) || hasn1_file_pem_oid_is(&oid,dh_key_agreement_oid,sizeof(dh_key_agreement_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_DH;
    }
    if(hasn1_file_pem_oid_is(&oid,ed25519_oid,sizeof(ed25519_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519;
    }
    if(hasn1_file_pem_oid_is(&oid,ed448_oid,sizeof(ed448_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_ED448;
    }
    if(hasn1_file_pem_oid_is(&oid,x25519_oid,sizeof(x25519_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_X25519;
    }
    if(hasn1_file_pem_oid_is(&oid,x448_oid,sizeof(x448_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_X448;
    }
    if(hasn1_file_pem_oid_is(&oid,sm2_oid,sizeof(sm2_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_SM2;
    }
    if(hasn1_file_pem_oid_is(&oid,gost2012_256_oid,sizeof(gost2012_256_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256;
    }
    if(hasn1_file_pem_oid_is(&oid,gost2012_512_oid,sizeof(gost2012_512_oid)))
    {
        return HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512;
    }
    if((oid.value_length == sizeof(pq_oid_prefix)+1)
            && (memcmp(oid.value,pq_oid_prefix,sizeof(pq_oid_prefix)) == 0)
            && (oid.value[sizeof(pq_oid_prefix)] >= 0x11)
            && (oid.value[sizeof(pq_oid_prefix)] <= 0x1F))
    {
        return (hasn1_file_pem_pkey_algorithm_t)(HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44
                +(oid.value[sizeof(pq_oid_prefix)]-0x11));
    }
    return HASN1_FILE_PEM_PKEY_ALGORITHM_UNKNOWN;
}

static bool hasn1_file_pem_tlv_integer_canonical(const hasn1_file_pem_tlv_t *tlv)
{
    if((tlv==NULL) || !hasn1_file_pem_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_INTEGER) || hasn1_file_pem_tlv_is_constructed(tlv))
    {
        return false;
    }
    if((tlv->value_length==0) || ((tlv->value[0]&0x80)!=0))
    {
        return false;
    }
    if((tlv->value_length>1) && (tlv->value[0]==0) && ((tlv->value[1]&0x80)==0))
    {
        return false;
    }
    return true;
}

static bool hasn1_file_pem_tlv_integer_u32(const hasn1_file_pem_tlv_t *tlv,uint32_t *value)
{
    if((tlv==NULL) || (value==NULL) || !hasn1_file_pem_tlv_integer_canonical(tlv))
    {
        return false;
    }
    const uint8_t *bytes=tlv->value;
    size_t length=tlv->value_length;
    if((length>1U) && (bytes[0]==0U))
    {
        bytes++;
        length--;
    }
    if(length>sizeof(uint32_t))
    {
        return false;
    }
    uint32_t result=0;
    for(size_t i=0; i<length; i++)
    {
        result=(result<<8)|bytes[i];
    }
    *value=result;
    return true;
}

static bool hasn1_file_pem_bit_string_content_valid(const uint8_t *value,size_t length,bool allow_empty)
{
    if((value==NULL) || (length==0U))
    {
        return allow_empty;
    }
    if(value[0]>7U)
    {
        return false;
    }
    if(length==1U)
    {
        return value[0]==0U;
    }
    uint8_t mask=(uint8_t)((1U<<value[0])-1U);
    return (value[length-1U]&mask)==0U;
}

static bool hasn1_file_pem_bit_string_tlv_valid(const hasn1_file_pem_tlv_t *tlv,bool allow_empty)
{
    return (tlv!=NULL) && hasn1_file_pem_tlv_is_universal(tlv,HASN1_BER_TYPE_TAG_BITSTRING)
           && !hasn1_file_pem_tlv_is_constructed(tlv)
           && hasn1_file_pem_bit_string_content_valid(tlv->value,tlv->value_length,allow_empty);
}

static bool hasn1_file_pem_validate_attributes(const uint8_t *data,size_t length)
{
    hasn1_file_pem_cursor_t cursor;
    cursor.data=data;
    cursor.length=length;
    while(cursor.length>0)
    {
        hasn1_file_pem_tlv_t attribute;
        if(!hasn1_file_pem_cursor_next(&cursor,&attribute)
                || !hasn1_file_pem_tlv_is_universal(&attribute,HASN1_BER_TYPE_TAG_SEQUENCE)
                || !hasn1_file_pem_tlv_is_constructed(&attribute))
        {
            return false;
        }
        hasn1_file_pem_cursor_t fields;
        fields.data=attribute.value;
        fields.length=attribute.value_length;
        hasn1_file_pem_tlv_t oid;
        hasn1_file_pem_tlv_t values;
        if(!hasn1_file_pem_cursor_next(&fields,&oid)
                || !hasn1_file_pem_tlv_is_universal(&oid,HASN1_BER_TYPE_TAG_IDENTIFIER)
                || hasn1_file_pem_tlv_is_constructed(&oid) || (oid.value_length==0U))
        {
            return false;
        }
        if(!hasn1_file_pem_cursor_next(&fields,&values)
                || !hasn1_file_pem_tlv_is_universal(&values,HASN1_BER_TYPE_TAG_SET)
                || !hasn1_file_pem_tlv_is_constructed(&values) || (fields.length!=0U))
        {
            return false;
        }
        hasn1_file_pem_cursor_t values_cursor;
        values_cursor.data=values.value;
        values_cursor.length=values.value_length;
        while(values_cursor.length>0)
        {
            hasn1_file_pem_tlv_t value;
            if(!hasn1_file_pem_cursor_next(&values_cursor,&value))
            {
                return false;
            }
        }
    }
    return cursor.length==0;
}

static bool hasn1_file_pem_validate_extensions(const hasn1_file_pem_tlv_t *tagged)
{
    if((tagged==NULL) || !hasn1_file_pem_tlv_is_context(tagged,3) || !hasn1_file_pem_tlv_is_constructed(tagged))
    {
        return false;
    }
    hasn1_file_pem_cursor_t outer;
    outer.data=tagged->value;
    outer.length=tagged->value_length;
    hasn1_file_pem_tlv_t sequence;
    if(!hasn1_file_pem_cursor_next(&outer,&sequence) || (outer.length!=0U)
            || !hasn1_file_pem_tlv_is_universal(&sequence,HASN1_BER_TYPE_TAG_SEQUENCE)
            || !hasn1_file_pem_tlv_is_constructed(&sequence))
    {
        return false;
    }
    hasn1_file_pem_cursor_t extensions;
    extensions.data=sequence.value;
    extensions.length=sequence.value_length;
    size_t count=0U;
    while(extensions.length>0)
    {
        hasn1_file_pem_tlv_t extension;
        if(!hasn1_file_pem_cursor_next(&extensions,&extension)
                || !hasn1_file_pem_tlv_is_universal(&extension,HASN1_BER_TYPE_TAG_SEQUENCE)
                || !hasn1_file_pem_tlv_is_constructed(&extension))
        {
            return false;
        }
        hasn1_file_pem_cursor_t fields;
        fields.data=extension.value;
        fields.length=extension.value_length;
        hasn1_file_pem_tlv_t oid;
        hasn1_file_pem_tlv_t field;
        if(!hasn1_file_pem_cursor_next(&fields,&oid)
                || !hasn1_file_pem_tlv_is_universal(&oid,HASN1_BER_TYPE_TAG_IDENTIFIER)
                || hasn1_file_pem_tlv_is_constructed(&oid) || (oid.value_length==0U))
        {
            return false;
        }
        if(!hasn1_file_pem_cursor_next(&fields,&field))
        {
            return false;
        }
        if(hasn1_file_pem_tlv_is_universal(&field,HASN1_BER_TYPE_TAG_BOOLEAN))
        {
            if(hasn1_file_pem_tlv_is_constructed(&field) || (field.value_length!=1U)
                    || ((field.value[0]!=0x00U) && (field.value[0]!=0xFFU)))
            {
                return false;
            }
            if(!hasn1_file_pem_cursor_next(&fields,&field))
            {
                return false;
            }
        }
        if((fields.length!=0U) || !hasn1_file_pem_tlv_is_universal(&field,HASN1_BER_TYPE_TAG_OCTETSTRING)
                || hasn1_file_pem_tlv_is_constructed(&field))
        {
            return false;
        }
        hasn1_file_pem_cursor_t prior;
        prior.data=sequence.value;
        prior.length=(size_t)(extension.raw-sequence.value);
        hasn1_file_pem_tlv_t prior_extension;
        while(hasn1_file_pem_cursor_next(&prior,&prior_extension))
        {
            if(!hasn1_file_pem_tlv_is_universal(&prior_extension,HASN1_BER_TYPE_TAG_SEQUENCE)
                    || !hasn1_file_pem_tlv_is_constructed(&prior_extension))
            {
                return false;
            }
            hasn1_file_pem_cursor_t prior_fields;
            prior_fields.data=prior_extension.value;
            prior_fields.length=prior_extension.value_length;
            hasn1_file_pem_tlv_t prior_oid;
            if(!hasn1_file_pem_cursor_next(&prior_fields,&prior_oid)
                    || !hasn1_file_pem_tlv_is_universal(&prior_oid,HASN1_BER_TYPE_TAG_IDENTIFIER))
            {
                return false;
            }
            if((prior_oid.value_length==oid.value_length)
                    && (memcmp(prior_oid.value,oid.value,oid.value_length)==0))
            {
                return false;
            }
        }
        if(prior.length!=0U)
        {
            return false;
        }
        count++;
    }
    return count>0U;
}

static bool hasn1_file_pem_parse_rsa_public_key_value(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_rsa_public_key_t *key)
{
    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t modulus;
    hasn1_file_pem_tlv_t public_exponent;
    if(!hasn1_file_pem_tlv_enter_sequence(tlv,&cursor))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&modulus) || !hasn1_file_pem_tlv_integer_canonical(&modulus))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&public_exponent) || !hasn1_file_pem_tlv_integer_canonical(&public_exponent))
    {
        return false;
    }
    if(cursor.length != 0)
    {
        return false;
    }

    hasn1_file_pem_slice_set(&key->modulus,&modulus);
    hasn1_file_pem_slice_set(&key->public_exponent,&public_exponent);

    return hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_MODULUS,&modulus)
           && hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_PUBLIC_EXPONENT,&public_exponent);
}

static bool hasn1_file_pem_parse_spki(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_rsa_public_key_t *rsa_key,hasn1_file_pem_pkey_t *pkey)
{
    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t algorithm;
    hasn1_file_pem_tlv_t public_key;
    if(!hasn1_file_pem_tlv_enter_sequence(tlv,&cursor))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&algorithm) || !hasn1_file_pem_tlv_is_universal(&algorithm,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&public_key) || !hasn1_file_pem_tlv_is_universal(&public_key,HASN1_BER_TYPE_TAG_BITSTRING))
    {
        return false;
    }
    if(cursor.length != 0)
    {
        return false;
    }

    hasn1_file_pem_slice_set(&rsa_key->algorithm,&algorithm);
    hasn1_file_pem_slice_set(&rsa_key->public_key,&public_key);
    hasn1_file_pem_slice_set(&pkey->algorithm,&algorithm);
    hasn1_file_pem_slice_set(&pkey->public_key,&public_key);
    pkey->algorithm_type = hasn1_file_pem_algorithm_type_get(&algorithm);

    if(!hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_ALGORITHM,&algorithm))
    {
        return false;
    }
    if(!hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_PUBLIC_KEY,&public_key))
    {
        return false;
    }

    if(pkey->algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        return true;
    }
    if((public_key.value_length < 1) || (public_key.value[0] != 0))
    {
        return false;
    }

    hasn1_file_pem_cursor_t key_cursor;
    key_cursor.data = public_key.value+1;
    key_cursor.length = public_key.value_length-1;
    hasn1_file_pem_tlv_t key_tlv;
    if(!hasn1_file_pem_cursor_next(&key_cursor,&key_tlv) || (key_cursor.length != 0))
    {
        return false;
    }
    return hasn1_file_pem_parse_rsa_public_key_value(context,&key_tlv,rsa_key);
}

static bool hasn1_file_pem_parse_rsa_private_key_value(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_rsa_private_key_t *key)
{
    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t fields[9];
    hasn1_file_pem_field_t field_types[9] =
    {
        HASN1_FILE_PEM_FIELD_VERSION,
        HASN1_FILE_PEM_FIELD_MODULUS,
        HASN1_FILE_PEM_FIELD_PUBLIC_EXPONENT,
        HASN1_FILE_PEM_FIELD_PRIVATE_EXPONENT,
        HASN1_FILE_PEM_FIELD_PRIME1,
        HASN1_FILE_PEM_FIELD_PRIME2,
        HASN1_FILE_PEM_FIELD_EXPONENT1,
        HASN1_FILE_PEM_FIELD_EXPONENT2,
        HASN1_FILE_PEM_FIELD_COEFFICIENT
    };
    hasn1_file_pem_slice_t *field_slices[9] =
    {
        &key->version,
        &key->modulus,
        &key->public_exponent,
        &key->private_exponent,
        &key->prime1,
        &key->prime2,
        &key->exponent1,
        &key->exponent2,
        &key->coefficient
    };

    if(!hasn1_file_pem_tlv_enter_sequence(tlv,&cursor))
    {
        return false;
    }
    for(size_t i = 0; i < sizeof(fields)/sizeof(fields[0]); i++)
    {
        if(!hasn1_file_pem_cursor_next(&cursor,&fields[i]) || !hasn1_file_pem_tlv_integer_canonical(&fields[i]))
        {
            return false;
        }
        hasn1_file_pem_slice_set(field_slices[i],&fields[i]);
    }

    hasn1_file_pem_tlv_t other_prime_infos;
    bool has_other_prime_infos = false;
    if(cursor.length > 0)
    {
        if(!hasn1_file_pem_cursor_next(&cursor,&other_prime_infos) || !hasn1_file_pem_tlv_is_universal(&other_prime_infos,HASN1_BER_TYPE_TAG_SEQUENCE))
        {
            return false;
        }
        hasn1_file_pem_slice_set(&key->other_prime_infos,&other_prime_infos);
        has_other_prime_infos = true;
    }

    for(size_t i = 0; i < sizeof(fields)/sizeof(fields[0]); i++)
    {
        if(!hasn1_file_pem_parse_emit(context,field_types[i],&fields[i]))
        {
            return false;
        }
    }
    if(has_other_prime_infos)
    {
        return hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_OTHER_PRIME_INFOS,&other_prime_infos);
    }
    return true;
}

static bool hasn1_file_pem_parse_pkcs8(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_rsa_private_key_t *rsa_key,hasn1_file_pem_pkey_t *pkey)
{
    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t version;
    hasn1_file_pem_tlv_t algorithm;
    hasn1_file_pem_tlv_t private_key;
    if(!hasn1_file_pem_tlv_enter_sequence(tlv,&cursor))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&version))
    {
        return false;
    }
    uint32_t version_value=0U;
    if(!hasn1_file_pem_tlv_integer_u32(&version,&version_value) || (version_value>1U))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&algorithm)
            || !hasn1_file_pem_tlv_is_universal(&algorithm,HASN1_BER_TYPE_TAG_SEQUENCE)
            || !hasn1_file_pem_tlv_is_constructed(&algorithm))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&private_key)
            || !hasn1_file_pem_tlv_is_universal(&private_key,HASN1_BER_TYPE_TAG_OCTETSTRING)
            || hasn1_file_pem_tlv_is_constructed(&private_key) || (private_key.value_length==0U))
    {
        return false;
    }
    bool has_attributes=false;
    bool has_public_key=false;
    while(cursor.length>0)
    {
        hasn1_file_pem_tlv_t optional;
        if(!hasn1_file_pem_cursor_next(&cursor,&optional))
        {
            return false;
        }
        if(hasn1_file_pem_tlv_is_context(&optional,0))
        {
            if(has_attributes || has_public_key || !hasn1_file_pem_tlv_is_constructed(&optional)
                    || !hasn1_file_pem_validate_attributes(optional.value,optional.value_length))
            {
                return false;
            }
            has_attributes=true;
        }
        else if(hasn1_file_pem_tlv_is_context(&optional,1))
        {
            if(has_public_key || (version_value!=1U) || hasn1_file_pem_tlv_is_constructed(&optional)
                    || !hasn1_file_pem_bit_string_content_valid(optional.value,optional.value_length,false))
            {
                return false;
            }
            has_public_key=true;
        }
        else
        {
            return false;
        }
    }
    if((version_value==1U) && !has_public_key)
    {
        return false;
    }
    if((version_value==0U) && has_public_key)
    {
        return false;
    }

    hasn1_file_pem_slice_set(&rsa_key->algorithm,&algorithm);
    hasn1_file_pem_slice_set(&rsa_key->private_key,&private_key);
    hasn1_file_pem_slice_set(&pkey->algorithm,&algorithm);
    hasn1_file_pem_slice_set(&pkey->private_key,&private_key);
    pkey->algorithm_type = hasn1_file_pem_algorithm_type_get(&algorithm);

    if(!hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_ALGORITHM,&algorithm))
    {
        return false;
    }
    if(!hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_PRIVATE_KEY,&private_key))
    {
        return false;
    }

    if(pkey->algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        return true;
    }

    hasn1_file_pem_cursor_t key_cursor;
    key_cursor.data = private_key.value;
    key_cursor.length = private_key.value_length;
    hasn1_file_pem_tlv_t key_tlv;
    if(!hasn1_file_pem_cursor_next(&key_cursor,&key_tlv) || (key_cursor.length != 0)
            || !hasn1_file_pem_tlv_is_universal(&key_tlv,HASN1_BER_TYPE_TAG_SEQUENCE)
            || !hasn1_file_pem_tlv_is_constructed(&key_tlv))
    {
        return false;
    }
    return hasn1_file_pem_parse_rsa_private_key_value(context,&key_tlv,rsa_key);
}

static bool hasn1_file_pem_parse_validity(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *validity,hasn1_file_pem_slice_t *not_before,hasn1_file_pem_slice_t *not_after)
{
    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t not_before_tlv;
    hasn1_file_pem_tlv_t not_after_tlv;
    if(!hasn1_file_pem_tlv_enter_sequence(validity,&cursor))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&not_before_tlv))
    {
        return false;
    }
    if(!hasn1_file_pem_tlv_is_universal(&not_before_tlv,HASN1_BER_TYPE_TAG_UTC)
            && !hasn1_file_pem_tlv_is_universal(&not_before_tlv,HASN1_BER_TYPE_TAG_GENERALIZEDTIME))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&not_after_tlv))
    {
        return false;
    }
    if(!hasn1_file_pem_tlv_is_universal(&not_after_tlv,HASN1_BER_TYPE_TAG_UTC)
            && !hasn1_file_pem_tlv_is_universal(&not_after_tlv,HASN1_BER_TYPE_TAG_GENERALIZEDTIME))
    {
        return false;
    }
    if(cursor.length != 0)
    {
        return false;
    }
    hasn1_file_pem_slice_set(not_before,&not_before_tlv);
    hasn1_file_pem_slice_set(not_after,&not_after_tlv);
    return hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_NOT_BEFORE,&not_before_tlv)
           && hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_NOT_AFTER,&not_after_tlv);
}

static bool hasn1_file_pem_parse_certificate_value(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_certificate_t *certificate)
{
    hasn1_file_pem_cursor_t outer_cursor;
    hasn1_file_pem_tlv_t tbs_certificate;
    hasn1_file_pem_tlv_t signature_algorithm;
    hasn1_file_pem_tlv_t signature;
    if(!hasn1_file_pem_tlv_enter_sequence(tlv,&outer_cursor))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&outer_cursor,&tbs_certificate) || !hasn1_file_pem_tlv_is_universal(&tbs_certificate,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&outer_cursor,&signature_algorithm) || !hasn1_file_pem_tlv_is_universal(&signature_algorithm,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&outer_cursor,&signature) || !hasn1_file_pem_tlv_is_universal(&signature,HASN1_BER_TYPE_TAG_BITSTRING))
    {
        return false;
    }
    if(outer_cursor.length != 0)
    {
        return false;
    }
    hasn1_file_pem_slice_set(&certificate->tbs_certificate,&tbs_certificate);
    hasn1_file_pem_slice_set(&certificate->signature_algorithm,&signature_algorithm);
    hasn1_file_pem_slice_set(&certificate->signature,&signature);

    hasn1_file_pem_cursor_t cursor;
    if(!hasn1_file_pem_tlv_enter_sequence(&tbs_certificate,&cursor))
    {
        return false;
    }

    hasn1_file_pem_tlv_t tlv_tmp;
    if(!hasn1_file_pem_cursor_next(&cursor,&tlv_tmp))
    {
        return false;
    }

    hasn1_file_pem_tlv_t version;
    bool has_version = false;
    uint32_t version_value = 0U;
    hasn1_file_pem_tlv_t serial_number;
    if(hasn1_file_pem_tlv_is_context(&tlv_tmp,0))
    {
        if(!hasn1_file_pem_tlv_is_constructed(&tlv_tmp))
        {
            return false;
        }
        hasn1_file_pem_cursor_t version_cursor;
        version_cursor.data = tlv_tmp.value;
        version_cursor.length = tlv_tmp.value_length;
        if(!hasn1_file_pem_cursor_next(&version_cursor,&version))
        {
            return false;
        }
        if(!hasn1_file_pem_tlv_integer_u32(&version,&version_value) || (version_value>2U))
        {
            return false;
        }
        if(version_cursor.length != 0)
        {
            return false;
        }
        has_version = true;
        if(!hasn1_file_pem_cursor_next(&cursor,&serial_number)
                || !hasn1_file_pem_tlv_is_universal(&serial_number,HASN1_BER_TYPE_TAG_INTEGER)
                || hasn1_file_pem_tlv_is_constructed(&serial_number))
        {
            return false;
        }
    }
    else
    {
        if(!hasn1_file_pem_tlv_is_universal(&tlv_tmp,HASN1_BER_TYPE_TAG_INTEGER)
                || hasn1_file_pem_tlv_is_constructed(&tlv_tmp))
        {
            return false;
        }
        serial_number = tlv_tmp;
    }

    hasn1_file_pem_tlv_t tbs_signature_algorithm;
    hasn1_file_pem_tlv_t issuer;
    hasn1_file_pem_tlv_t validity;
    hasn1_file_pem_tlv_t subject;
    hasn1_file_pem_tlv_t subject_public_key_info;
    if(!hasn1_file_pem_cursor_next(&cursor,&tbs_signature_algorithm) || !hasn1_file_pem_tlv_is_universal(&tbs_signature_algorithm,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&issuer) || !hasn1_file_pem_tlv_is_universal(&issuer,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&validity) || !hasn1_file_pem_tlv_is_universal(&validity,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&subject) || !hasn1_file_pem_tlv_is_universal(&subject,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&subject_public_key_info) || !hasn1_file_pem_tlv_is_universal(&subject_public_key_info,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }

    if(has_version)
    {
        hasn1_file_pem_slice_set(&certificate->version,&version);
    }
    hasn1_file_pem_slice_set(&certificate->serial_number,&serial_number);
    hasn1_file_pem_slice_set(&certificate->tbs_signature_algorithm,&tbs_signature_algorithm);
    hasn1_file_pem_slice_set(&certificate->issuer,&issuer);
    hasn1_file_pem_slice_set(&certificate->subject,&subject);
    hasn1_file_pem_slice_set(&certificate->subject_public_key_info,&subject_public_key_info);

    if(!hasn1_file_pem_parse_validity(context,&validity,&certificate->not_before,&certificate->not_after))
    {
        return false;
    }

    int last_optional = 0;
    while(cursor.length > 0)
    {
        hasn1_file_pem_tlv_t optional;
        if(!hasn1_file_pem_cursor_next(&cursor,&optional))
        {
            return false;
        }
        if(hasn1_file_pem_tlv_is_context(&optional,1))
        {
            if((last_optional>=1) || has_version==false || (version_value<1U)
                    || hasn1_file_pem_tlv_is_constructed(&optional)
                    || !hasn1_file_pem_bit_string_content_valid(optional.value,optional.value_length,false))
            {
                return false;
            }
            hasn1_file_pem_slice_set(&certificate->issuer_unique_id,&optional);
            last_optional=1;
        }
        else if(hasn1_file_pem_tlv_is_context(&optional,2))
        {
            if((last_optional>=2) || has_version==false || (version_value<1U)
                    || hasn1_file_pem_tlv_is_constructed(&optional)
                    || !hasn1_file_pem_bit_string_content_valid(optional.value,optional.value_length,false))
            {
                return false;
            }
            hasn1_file_pem_slice_set(&certificate->subject_unique_id,&optional);
            last_optional=2;
        }
        else if(hasn1_file_pem_tlv_is_context(&optional,3))
        {
            if((last_optional>=3) || has_version==false || (version_value!=2U)
                    || !hasn1_file_pem_validate_extensions(&optional))
            {
                return false;
            }
            hasn1_file_pem_slice_set(&certificate->extensions,&optional);
            last_optional=3;
        }
        else
        {
            return false;
        }
    }

    if(has_version && !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_VERSION,&version))
    {
        return false;
    }
    if(!hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_TBS_CERTIFICATE,&tbs_certificate)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SERIAL_NUMBER,&serial_number)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_TBS_SIGNATURE_ALGORITHM,&tbs_signature_algorithm)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_ISSUER,&issuer)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SUBJECT,&subject)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SUBJECT_PUBLIC_KEY_INFO,&subject_public_key_info)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SIGNATURE_ALGORITHM,&signature_algorithm)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SIGNATURE,&signature))
    {
        return false;
    }
    if((certificate->issuer_unique_id.length > 0) && !hasn1_file_pem_parse_emit_slice(context,HASN1_FILE_PEM_FIELD_ISSUER_UNIQUE_ID,&certificate->issuer_unique_id))
    {
        return false;
    }
    if((certificate->subject_unique_id.length > 0) && !hasn1_file_pem_parse_emit_slice(context,HASN1_FILE_PEM_FIELD_SUBJECT_UNIQUE_ID,&certificate->subject_unique_id))
    {
        return false;
    }
    if((certificate->extensions.length > 0) && !hasn1_file_pem_parse_emit_slice(context,HASN1_FILE_PEM_FIELD_EXTENSIONS,&certificate->extensions))
    {
        return false;
    }
    return true;
}

static bool hasn1_file_pem_parse_certificate_request_value(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_certificate_request_t *request)
{
    hasn1_file_pem_cursor_t outer_cursor;
    hasn1_file_pem_tlv_t certification_request_info;
    hasn1_file_pem_tlv_t signature_algorithm;
    hasn1_file_pem_tlv_t signature;
    if(!hasn1_file_pem_tlv_enter_sequence(tlv,&outer_cursor))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&outer_cursor,&certification_request_info) || !hasn1_file_pem_tlv_is_universal(&certification_request_info,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&outer_cursor,&signature_algorithm) || !hasn1_file_pem_tlv_is_universal(&signature_algorithm,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&outer_cursor,&signature) || !hasn1_file_pem_tlv_is_universal(&signature,HASN1_BER_TYPE_TAG_BITSTRING))
    {
        return false;
    }
    if(outer_cursor.length != 0)
    {
        return false;
    }
    hasn1_file_pem_slice_set(&request->certification_request_info,&certification_request_info);
    hasn1_file_pem_slice_set(&request->signature_algorithm,&signature_algorithm);
    hasn1_file_pem_slice_set(&request->signature,&signature);

    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t version;
    hasn1_file_pem_tlv_t subject;
    hasn1_file_pem_tlv_t subject_public_key_info;
    if(!hasn1_file_pem_tlv_enter_sequence(&certification_request_info,&cursor))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&version) || !hasn1_file_pem_tlv_is_universal(&version,HASN1_BER_TYPE_TAG_INTEGER))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&subject) || !hasn1_file_pem_tlv_is_universal(&subject,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&subject_public_key_info) || !hasn1_file_pem_tlv_is_universal(&subject_public_key_info,HASN1_BER_TYPE_TAG_SEQUENCE))
    {
        return false;
    }

    hasn1_file_pem_tlv_t attributes;
    bool has_attributes = false;
    if(cursor.length > 0)
    {
        if(!hasn1_file_pem_cursor_next(&cursor,&attributes) || !hasn1_file_pem_tlv_is_context(&attributes,0))
        {
            return false;
        }
        hasn1_file_pem_slice_set(&request->attributes,&attributes);
        has_attributes = true;
    }
    if(cursor.length != 0)
    {
        return false;
    }

    hasn1_file_pem_slice_set(&request->version,&version);
    hasn1_file_pem_slice_set(&request->subject,&subject);
    hasn1_file_pem_slice_set(&request->subject_public_key_info,&subject_public_key_info);

    if(!hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_CERTIFICATION_REQUEST_INFO,&certification_request_info)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_VERSION,&version)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SUBJECT,&subject)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SUBJECT_PUBLIC_KEY_INFO,&subject_public_key_info)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SIGNATURE_ALGORITHM,&signature_algorithm)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_SIGNATURE,&signature))
    {
        return false;
    }
    if(has_attributes)
    {
        return hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_ATTRIBUTES,&attributes);
    }
    return true;
}

static bool hasn1_file_pem_parse_dsa_private_key_value(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_dsa_private_key_t *key,hasn1_file_pem_pkey_t *pkey)
{
    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t fields[6];
    hasn1_file_pem_field_t field_types[6] =
    {
        HASN1_FILE_PEM_FIELD_VERSION,
        HASN1_FILE_PEM_FIELD_P,
        HASN1_FILE_PEM_FIELD_Q,
        HASN1_FILE_PEM_FIELD_G,
        HASN1_FILE_PEM_FIELD_PUBLIC_KEY,
        HASN1_FILE_PEM_FIELD_PRIVATE_KEY
    };
    hasn1_file_pem_slice_t *field_slices[6] =
    {
        &key->version,
        &key->p,
        &key->q,
        &key->g,
        &key->public_key,
        &key->private_key
    };
    if(!hasn1_file_pem_tlv_enter_sequence(tlv,&cursor))
    {
        return false;
    }
    for(size_t i = 0; i < sizeof(fields)/sizeof(fields[0]); i++)
    {
        if(!hasn1_file_pem_cursor_next(&cursor,&fields[i]) || !hasn1_file_pem_tlv_is_universal(&fields[i],HASN1_BER_TYPE_TAG_INTEGER))
        {
            return false;
        }
        hasn1_file_pem_slice_set(field_slices[i],&fields[i]);
    }
    if(cursor.length != 0)
    {
        return false;
    }
    pkey->algorithm_type = HASN1_FILE_PEM_PKEY_ALGORITHM_DSA;
    for(size_t i = 0; i < sizeof(fields)/sizeof(fields[0]); i++)
    {
        if(!hasn1_file_pem_parse_emit(context,field_types[i],&fields[i]))
        {
            return false;
        }
    }
    return true;
}

static bool hasn1_file_pem_parse_ec_private_key_value(hasn1_file_pem_parse_context_t *context,const hasn1_file_pem_tlv_t *tlv,hasn1_file_pem_ec_private_key_t *key,hasn1_file_pem_pkey_t *pkey)
{
    hasn1_file_pem_cursor_t cursor;
    hasn1_file_pem_tlv_t version;
    hasn1_file_pem_tlv_t private_key;
    if(!hasn1_file_pem_tlv_enter_sequence(tlv,&cursor))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&version) || !hasn1_file_pem_tlv_is_universal(&version,HASN1_BER_TYPE_TAG_INTEGER))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&cursor,&private_key) || !hasn1_file_pem_tlv_is_universal(&private_key,HASN1_BER_TYPE_TAG_OCTETSTRING))
    {
        return false;
    }
    hasn1_file_pem_slice_set(&key->version,&version);
    hasn1_file_pem_slice_set(&key->private_key,&private_key);

    hasn1_file_pem_tlv_t parameters;
    bool has_parameters = false;
    hasn1_file_pem_tlv_t public_key;
    bool has_public_key = false;
    while(cursor.length > 0)
    {
        hasn1_file_pem_tlv_t optional;
        if(!hasn1_file_pem_cursor_next(&cursor,&optional))
        {
            return false;
        }
        if(hasn1_file_pem_tlv_is_context(&optional,0) && hasn1_file_pem_tlv_is_constructed(&optional))
        {
            hasn1_file_pem_cursor_t parameters_cursor;
            parameters_cursor.data = optional.value;
            parameters_cursor.length = optional.value_length;
            if(!hasn1_file_pem_cursor_next(&parameters_cursor,&parameters) || (parameters_cursor.length != 0))
            {
                return false;
            }
            hasn1_file_pem_slice_set(&key->parameters,&parameters);
            has_parameters = true;
        }
        else if(hasn1_file_pem_tlv_is_context(&optional,1) && hasn1_file_pem_tlv_is_constructed(&optional))
        {
            hasn1_file_pem_cursor_t public_key_cursor;
            public_key_cursor.data = optional.value;
            public_key_cursor.length = optional.value_length;
            if(!hasn1_file_pem_cursor_next(&public_key_cursor,&public_key) || (public_key_cursor.length != 0)
                    || !hasn1_file_pem_tlv_is_universal(&public_key,HASN1_BER_TYPE_TAG_BITSTRING))
            {
                return false;
            }
            hasn1_file_pem_slice_set(&key->public_key,&public_key);
            has_public_key = true;
        }
        else
        {
            return false;
        }
    }

    pkey->algorithm_type = HASN1_FILE_PEM_PKEY_ALGORITHM_EC;
    if(!hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_VERSION,&version)
            || !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_PRIVATE_KEY,&private_key))
    {
        return false;
    }
    if(has_parameters && !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_PARAMETERS,&parameters))
    {
        return false;
    }
    if(has_public_key && !hasn1_file_pem_parse_emit(context,HASN1_FILE_PEM_FIELD_PUBLIC_KEY,&public_key))
    {
        return false;
    }
    return true;
}

static bool hasn1_file_pem_label_is(const char *label,size_t label_length,const char *name)
{
    size_t name_length = strlen(name);
    return (label_length == name_length) && (memcmp(label,name,name_length) == 0);
}

hasn1_file_pem_object_type_t hasn1_file_pem_object_type_get(const char *label,size_t label_length)
{
    if(label == NULL)
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_UNKNOWN;
    }
    if(hasn1_file_pem_label_is(label,label_length,"RSA PUBLIC KEY"))
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_RSA_PUBLIC_KEY;
    }
    if(hasn1_file_pem_label_is(label,label_length,"PUBLIC KEY"))
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY;
    }
    if(hasn1_file_pem_label_is(label,label_length,"RSA PRIVATE KEY"))
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY;
    }
    if(hasn1_file_pem_label_is(label,label_length,"PRIVATE KEY"))
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY;
    }
    if(hasn1_file_pem_label_is(label,label_length,"DSA PRIVATE KEY"))
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_DSA_PRIVATE_KEY;
    }
    if(hasn1_file_pem_label_is(label,label_length,"EC PRIVATE KEY")
            || hasn1_file_pem_label_is(label,label_length,"SM2 PRIVATE KEY"))
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY;
    }
    if(hasn1_file_pem_label_is(label,label_length,"CERTIFICATE")
            || hasn1_file_pem_label_is(label,label_length,"X509 CERTIFICATE")
            || hasn1_file_pem_label_is(label,label_length,"TRUSTED CERTIFICATE"))
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE;
    }
    if(hasn1_file_pem_label_is(label,label_length,"CERTIFICATE REQUEST")
            || hasn1_file_pem_label_is(label,label_length,"NEW CERTIFICATE REQUEST"))
    {
        return HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE_REQUEST;
    }
    return HASN1_FILE_PEM_OBJECT_TYPE_UNKNOWN;
}

bool hasn1_file_pem_slice_value(const hasn1_file_pem_slice_t *slice,hasn1_file_pem_slice_t *value)
{
    if((slice == NULL) || (value == NULL) || (slice->data == NULL) || (slice->length == 0))
    {
        return false;
    }
    hasn1_file_pem_cursor_t cursor;
    cursor.data = slice->data;
    cursor.length = slice->length;
    hasn1_file_pem_tlv_t tlv;
    if(!hasn1_file_pem_cursor_next(&cursor,&tlv) || (cursor.length != 0))
    {
        return false;
    }
    value->data = tlv.value;
    value->length = tlv.value_length;
    return true;
}

bool hasn1_file_pem_parse_object(const uint8_t *der,size_t der_length,const char *label,hasn1_file_pem_object_t *object,hasn1_file_pem_field_callback_t callback,void *usr)
{
    if((der == NULL) || (der_length == 0) || (label == NULL))
    {
        return false;
    }
    size_t label_length = strlen(label);
    if(label_length > HASN1_FILE_PEM_LABEL_MAX_LENGTH)
    {
        return false;
    }
    hasn1_file_pem_object_type_t type = hasn1_file_pem_object_type_get(label,label_length);
    if(type == HASN1_FILE_PEM_OBJECT_TYPE_UNKNOWN)
    {
        return false;
    }

    hasn1_file_pem_object_t local_object;
    hasn1_file_pem_object_t *current_object = (object != NULL)?object:&local_object;
    memset(current_object,0,sizeof(*current_object));
    current_object->type = type;
    memcpy(current_object->label,label,label_length);
    current_object->label[label_length] = '\0';
    current_object->der.data = der;
    current_object->der.length = der_length;

    hasn1_file_pem_parse_context_t context;
    context.object = current_object;
    context.callback = callback;
    context.usr = usr;

    hasn1_file_pem_cursor_t cursor;
    cursor.data = der;
    cursor.length = der_length;
    hasn1_file_pem_tlv_t tlv;
    if(!hasn1_file_pem_cursor_next(&cursor,&tlv) || (cursor.length != 0))
    {
        return false;
    }

    switch(type)
    {
    case HASN1_FILE_PEM_OBJECT_TYPE_RSA_PUBLIC_KEY:
    {
        current_object->data.pkey.algorithm_type = HASN1_FILE_PEM_PKEY_ALGORITHM_RSA;
        return hasn1_file_pem_parse_rsa_public_key_value(&context,&tlv,&current_object->data.rsa_public_key);
    }
    case HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY:
    {
        return hasn1_file_pem_parse_spki(&context,&tlv,&current_object->data.rsa_public_key,&current_object->data.pkey);
    }
    case HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY:
    {
        current_object->data.pkey.algorithm_type = HASN1_FILE_PEM_PKEY_ALGORITHM_RSA;
        return hasn1_file_pem_parse_rsa_private_key_value(&context,&tlv,&current_object->data.rsa_private_key);
    }
    case HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY:
    {
        return hasn1_file_pem_parse_pkcs8(&context,&tlv,&current_object->data.rsa_private_key,&current_object->data.pkey);
    }
    case HASN1_FILE_PEM_OBJECT_TYPE_DSA_PRIVATE_KEY:
    {
        return hasn1_file_pem_parse_dsa_private_key_value(&context,&tlv,&current_object->data.dsa_private_key,&current_object->data.pkey);
    }
    case HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY:
    {
        return hasn1_file_pem_parse_ec_private_key_value(&context,&tlv,&current_object->data.ec_private_key,&current_object->data.pkey);
    }
    case HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE:
    {
        return hasn1_file_pem_parse_certificate_value(&context,&tlv,&current_object->data.certificate);
    }
    case HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE_REQUEST:
    {
        return hasn1_file_pem_parse_certificate_request_value(&context,&tlv,&current_object->data.certificate_request);
    }
    default:
        break;
    }
    return false;
}

#ifndef HASN1_FILE_PEM_BLOCK_MAX_LENGTH
#define HASN1_FILE_PEM_BLOCK_MAX_LENGTH 8192
#endif // HASN1_FILE_PEM_BLOCK_MAX_LENGTH

#ifndef HASN1_FILE_PEM_RSA_MAX_BYTES
#define HASN1_FILE_PEM_RSA_MAX_BYTES 512
#endif // HASN1_FILE_PEM_RSA_MAX_BYTES

typedef struct
{
    uint8_t *data;
    size_t length;
    size_t capacity;
} hasn1_file_pem_der_writer_t;

static bool hasn1_file_pem_der_writer_append_raw(hasn1_file_pem_der_writer_t *writer,const uint8_t *data,size_t length)
{
    if((writer == NULL) || (length > writer->capacity-writer->length))
    {
        return false;
    }
    if((data != NULL) && (length > 0))
    {
        memcpy(&writer->data[writer->length],data,length);
    }
    writer->length += length;
    return true;
}

static bool hasn1_file_pem_der_writer_append_type(hasn1_file_pem_der_writer_t *writer,const hasn1_ber_type_t *type,const uint8_t *value,size_t value_length)
{
    if((writer == NULL) || (type == NULL))
    {
        return false;
    }
    hasn1_ber_value_t ber_value;
    ber_value.value = value;
    ber_value.length = value_length;
    size_t length = hasn1_ber_encode(type,&ber_value,&writer->data[writer->length],writer->capacity-writer->length);
    if(length == 0)
    {
        return false;
    }
    writer->length += length;
    return true;
}

static bool hasn1_file_pem_der_writer_append_tlv(hasn1_file_pem_der_writer_t *writer,uint8_t tag,bool constructed,const uint8_t *value,size_t value_length)
{
    hasn1_ber_type_t type;
    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
    hasn1_ber_type_p_c_set(&type,constructed?HASN1_BER_TYPE_CONSTRUCTED:HASN1_BER_TYPE_PRIMITIVE);
    hasn1_ber_type_tag_set(&type,tag);
    return hasn1_file_pem_der_writer_append_type(writer,&type,value,value_length);
}

static bool hasn1_file_pem_der_writer_append_context(hasn1_file_pem_der_writer_t *writer,uint64_t tag,bool constructed,const uint8_t *value,size_t value_length)
{
    hasn1_ber_type_t type;
    memset(&type,0,sizeof(type));
    hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC);
    hasn1_ber_type_p_c_set(&type,constructed?HASN1_BER_TYPE_CONSTRUCTED:HASN1_BER_TYPE_PRIMITIVE);
    hasn1_ber_type_tag_set(&type,tag);
    return hasn1_file_pem_der_writer_append_type(writer,&type,value,value_length);
}

static bool hasn1_file_pem_der_writer_append_integer(hasn1_file_pem_der_writer_t *writer,const uint8_t *bytes,size_t bytes_length)
{
    uint8_t value[HASN1_FILE_PEM_RSA_MAX_BYTES+1];
    if((bytes_length > HASN1_FILE_PEM_RSA_MAX_BYTES) || ((bytes_length > 0) && (bytes == NULL)))
    {
        return false;
    }
    size_t offset = 0;
    while((offset < bytes_length) && (bytes[offset] == 0))
    {
        offset++;
    }
    size_t length = bytes_length-offset;
    if(length == 0)
    {
        value[0] = 0;
        length = 1;
    }
    else if((bytes[offset] & 0x80) != 0)
    {
        value[0] = 0;
        memcpy(&value[1],&bytes[offset],length);
        length++;
    }
    else
    {
        memcpy(value,&bytes[offset],length);
    }
    return hasn1_file_pem_der_writer_append_tlv(writer,HASN1_BER_TYPE_TAG_INTEGER,false,value,length);
}

static bool hasn1_file_pem_der_writer_append_sequence(hasn1_file_pem_der_writer_t *writer,const uint8_t *value,size_t value_length)
{
    return hasn1_file_pem_der_writer_append_tlv(writer,HASN1_BER_TYPE_TAG_SEQUENCE,true,value,value_length);
}

static bool hasn1_file_pem_der_writer_append_oid(hasn1_file_pem_der_writer_t *writer,const uint8_t *value,size_t value_length)
{
    return hasn1_file_pem_der_writer_append_tlv(writer,HASN1_BER_TYPE_TAG_IDENTIFIER,false,value,value_length);
}

static bool hasn1_file_pem_der_writer_append_null(hasn1_file_pem_der_writer_t *writer)
{
    return hasn1_file_pem_der_writer_append_tlv(writer,HASN1_BER_TYPE_TAG_NULL,false,NULL,0);
}

static bool hasn1_file_pem_der_writer_append_octet_string(hasn1_file_pem_der_writer_t *writer,const uint8_t *value,size_t value_length)
{
    return hasn1_file_pem_der_writer_append_tlv(writer,HASN1_BER_TYPE_TAG_OCTETSTRING,false,value,value_length);
}

static bool hasn1_file_pem_der_writer_append_bit_string(hasn1_file_pem_der_writer_t *writer,const uint8_t *value,size_t value_length)
{
    return hasn1_file_pem_der_writer_append_tlv(writer,HASN1_BER_TYPE_TAG_BITSTRING,false,value,value_length);
}

#ifndef HASN1_FILE_PEM_BLOCK_HEADER_MAX_LENGTH
#define HASN1_FILE_PEM_BLOCK_HEADER_MAX_LENGTH 256
#endif // HASN1_FILE_PEM_BLOCK_HEADER_MAX_LENGTH

typedef enum
{
    HASN1_FILE_PEM_BLOCK_CIPHER_NONE = 0,
    HASN1_FILE_PEM_BLOCK_CIPHER_AES128_CBC,
    HASN1_FILE_PEM_BLOCK_CIPHER_AES192_CBC,
    HASN1_FILE_PEM_BLOCK_CIPHER_AES256_CBC,
    HASN1_FILE_PEM_BLOCK_CIPHER_DES_EDE3_CBC
}   hasn1_file_pem_block_cipher_t;

static bool hasn1_file_pem_is_header_space(uint8_t c)
{
    return (c == ' ') || (c == '\t');
}

static bool hasn1_file_pem_header_value(const char *header,size_t header_length,const char *name,const char **value,size_t *value_length)
{
    size_t name_length = strlen(name);
    size_t offset = 0;
    while(offset < header_length)
    {
        size_t end = offset;
        while((end < header_length) && (header[end] != '\n'))
        {
            end++;
        }
        if((end-offset > name_length)
                && (memcmp(header+offset,name,name_length) == 0)
                && (header[offset+name_length] == ':'))
        {
            size_t start = offset+name_length+1;
            while((start < end) && hasn1_file_pem_is_header_space((uint8_t)header[start]))
            {
                start++;
            }
            size_t stop = end;
            while((stop > start) && hasn1_file_pem_is_header_space((uint8_t)header[stop-1]))
            {
                stop--;
            }
            *value = header+start;
            *value_length = stop-start;
            return true;
        }
        offset = end+1;
    }
    return false;
}

static bool hasn1_file_pem_header_is_encrypted(const char *header,size_t header_length)
{
    static const char proc_type[] = "4,ENCRYPTED";
    const char *value = NULL;
    size_t value_length = 0;
    return hasn1_file_pem_header_value(header,header_length,"Proc-Type",&value,&value_length)
           && (value_length == sizeof(proc_type)-1)
           && (memcmp(value,proc_type,sizeof(proc_type)-1) == 0);
}

static bool hasn1_file_pem_name_equal(const char *name,size_t name_length,const char *expected)
{
    size_t expected_length = strlen(expected);
    if(name_length != expected_length)
    {
        return false;
    }
    for(size_t i = 0; i < name_length; i++)
    {
        char a = name[i];
        char b = expected[i];
        if((a >= 'a') && (a <= 'z'))
        {
            a = (char)(a-'a'+'A');
        }
        if((b >= 'a') && (b <= 'z'))
        {
            b = (char)(b-'a'+'A');
        }
        if(a != b)
        {
            return false;
        }
    }
    return true;
}

static int hasn1_file_pem_hex_nibble(char c)
{
    if((c >= '0') && (c <= '9'))
    {
        return c-'0';
    }
    if((c >= 'a') && (c <= 'f'))
    {
        return c-'a'+10;
    }
    if((c >= 'A') && (c <= 'F'))
    {
        return c-'A'+10;
    }
    return -1;
}

static bool hasn1_file_pem_hex_decode(const char *text,size_t text_length,uint8_t *value,size_t value_length)
{
    if(text_length != value_length*2)
    {
        return false;
    }
    for(size_t i = 0; i < value_length; i++)
    {
        int high = hasn1_file_pem_hex_nibble(text[i*2]);
        int low = hasn1_file_pem_hex_nibble(text[i*2+1]);
        if((high < 0) || (low < 0))
        {
            return false;
        }
        value[i] = (uint8_t)((high<<4)|low);
    }
    return true;
}

static bool hasn1_file_pem_dek_info_parse(const char *value,size_t value_length,hasn1_file_pem_block_cipher_t *cipher,uint8_t *iv,size_t *iv_length,size_t *key_length,size_t *block_size)
{
    const char *comma = (const char *)memchr(value,',',value_length);
    if(comma == NULL)
    {
        return false;
    }
    size_t cipher_length = (size_t)(comma-value);
    while((cipher_length > 0) && hasn1_file_pem_is_header_space((uint8_t)value[cipher_length-1]))
    {
        cipher_length--;
    }
    const char *iv_text = comma+1;
    size_t iv_text_length = value_length-(size_t)(iv_text-value);
    while((iv_text_length > 0) && hasn1_file_pem_is_header_space((uint8_t)iv_text[0]))
    {
        iv_text++;
        iv_text_length--;
    }
    while((iv_text_length > 0) && hasn1_file_pem_is_header_space((uint8_t)iv_text[iv_text_length-1]))
    {
        iv_text_length--;
    }

    size_t expected_iv_length = 0;
    if(hasn1_file_pem_name_equal(value,cipher_length,"AES-128-CBC"))
    {
        *cipher = HASN1_FILE_PEM_BLOCK_CIPHER_AES128_CBC;
        *key_length = 16;
        expected_iv_length = 16;
        *block_size = 16;
    }
    else if(hasn1_file_pem_name_equal(value,cipher_length,"AES-192-CBC"))
    {
        *cipher = HASN1_FILE_PEM_BLOCK_CIPHER_AES192_CBC;
        *key_length = 24;
        expected_iv_length = 16;
        *block_size = 16;
    }
    else if(hasn1_file_pem_name_equal(value,cipher_length,"AES-256-CBC"))
    {
        *cipher = HASN1_FILE_PEM_BLOCK_CIPHER_AES256_CBC;
        *key_length = 32;
        expected_iv_length = 16;
        *block_size = 16;
    }
    else if(hasn1_file_pem_name_equal(value,cipher_length,"DES-EDE3-CBC"))
    {
        *cipher = HASN1_FILE_PEM_BLOCK_CIPHER_DES_EDE3_CBC;
        *key_length = 24;
        expected_iv_length = 8;
        *block_size = 8;
    }
    else
    {
        return false;
    }
    if(!hasn1_file_pem_hex_decode(iv_text,iv_text_length,iv,expected_iv_length))
    {
        return false;
    }
    *iv_length = expected_iv_length;
    return true;
}

static void hasn1_file_pem_evp_bytes_to_key_clear(hmd5_context_t *md5,uint8_t *digest,uint8_t *previous)
{
    if(md5 != NULL)
    {
        hsecure_zero(md5,sizeof(*md5));
    }
    if(digest != NULL)
    {
        hsecure_zero(digest,16);
    }
    if(previous != NULL)
    {
        hsecure_zero(previous,16);
    }
}

static bool hasn1_file_pem_evp_bytes_to_key(const uint8_t *salt,size_t salt_length,const uint8_t *password,size_t password_length,uint8_t *key,size_t key_length)
{
    hmd5_context_t md5;
    uint8_t digest[16];
    uint8_t previous[16];
    size_t previous_length = 0;
    size_t offset = 0;
    while(offset < key_length)
    {
        if(hmd5_starts(&md5) != 0)
        {
            hasn1_file_pem_evp_bytes_to_key_clear(&md5,digest,previous);
            return false;
        }
        if((previous_length > 0) && (hmd5_update(&md5,previous,previous_length) != 0))
        {
            hasn1_file_pem_evp_bytes_to_key_clear(&md5,digest,previous);
            return false;
        }
        if((password_length > 0) && (hmd5_update(&md5,password,password_length) != 0))
        {
            hasn1_file_pem_evp_bytes_to_key_clear(&md5,digest,previous);
            return false;
        }
        if((salt_length > 0) && (hmd5_update(&md5,salt,salt_length) != 0))
        {
            hasn1_file_pem_evp_bytes_to_key_clear(&md5,digest,previous);
            return false;
        }
        if(hmd5_finish(&md5,digest) != 0)
        {
            hasn1_file_pem_evp_bytes_to_key_clear(&md5,digest,previous);
            return false;
        }
        size_t copy_length = key_length-offset;
        if(copy_length > sizeof(digest))
        {
            copy_length = sizeof(digest);
        }
        memcpy(&key[offset],digest,copy_length);
        memcpy(previous,digest,sizeof(previous));
        previous_length = sizeof(previous);
        offset += copy_length;
    }
    hasn1_file_pem_evp_bytes_to_key_clear(&md5,digest,previous);
    return true;
}

static bool hasn1_file_pem_pkcs7_unpad(uint8_t *data,size_t *length,size_t block_size)
{
    size_t data_length = *length;
    if((data_length == 0) || ((data_length%block_size) != 0))
    {
        return false;
    }
    uint8_t padding = data[data_length-1];
    if((padding == 0) || (padding > block_size) || (padding > data_length))
    {
        return false;
    }
    for(size_t i = 0; i < padding; i++)
    {
        if(data[data_length-1-i] != padding)
        {
            return false;
        }
    }
    *length = data_length-padding;
    return true;
}

static bool hasn1_file_pem_decrypt_traditional(const char *header,size_t header_length,const uint8_t *password,size_t password_length,uint8_t *data,size_t *length)
{
    const char *dek_info = NULL;
    size_t dek_info_length = 0;
    if(!hasn1_file_pem_header_value(header,header_length,"DEK-Info",&dek_info,&dek_info_length))
    {
        return false;
    }
    hasn1_file_pem_block_cipher_t cipher = HASN1_FILE_PEM_BLOCK_CIPHER_NONE;
    uint8_t iv[16];
    size_t iv_length = 0;
    size_t key_length = 0;
    size_t block_size = 0;
    if(!hasn1_file_pem_dek_info_parse(dek_info,dek_info_length,&cipher,iv,&iv_length,&key_length,&block_size))
    {
        return false;
    }
    if((cipher == HASN1_FILE_PEM_BLOCK_CIPHER_NONE) || (*length == 0) || ((*length%block_size) != 0))
    {
        return false;
    }
    uint8_t key[32];
    if(!hasn1_file_pem_evp_bytes_to_key(iv,8,password,password_length,key,key_length))
    {
        hsecure_zero(key,sizeof(key));
        return false;
    }
    bool ok = false;
    bool unpadded = false;
    if(cipher == HASN1_FILE_PEM_BLOCK_CIPHER_DES_EDE3_CBC)
    {
        hdes3_key_t des3;
        if(hdes3_set_key_ede(key,&des3) == 0)
        {
            uint8_t local_iv[8];
            uint8_t *plain = (uint8_t *)hmalloc(*length);
            if(plain != NULL)
            {
                memcpy(local_iv,iv,iv_length);
                hdes3_cbc_encrypt(&des3,local_iv,data,plain,*length,false);
                hsecure_zero(local_iv,sizeof(local_iv));
                size_t plain_length = *length;
                if(hasn1_file_pem_pkcs7_unpad(plain,&plain_length,block_size) && (plain_length >= 2) && (plain[0] == 0x30))
                {
                    memcpy(data,plain,plain_length);
                    *length = plain_length;
                    unpadded = true;
                    ok = true;
                }
                else
                {
                    hsecure_zero(plain,*length);
                }
                hfree(plain);
            }
        }
        hsecure_zero(&des3,sizeof(des3));
    }
    else
    {
        haes_key_t aes;
        if(haes_set_decrypt_key(key,(int)(key_length*8),&aes) == 0)
        {
            uint8_t local_iv[16];
            memcpy(local_iv,iv,iv_length);
            haes_cbc_encrypt(data,data,*length,&aes,local_iv,false);
            hsecure_zero(local_iv,sizeof(local_iv));
            ok = true;
        }
        hsecure_zero(&aes,sizeof(aes));
    }
    hsecure_zero(key,sizeof(key));
    if(!ok)
    {
        return false;
    }
    if(!unpadded)
    {
        if(!hasn1_file_pem_pkcs7_unpad(data,length,block_size) || (*length < 2) || (data[0] != 0x30))
        {
            hsecure_zero(data,*length);
            return false;
        }
    }
    return true;
}

typedef bool (*hasn1_file_pem_block_handler_t)(void *usr,const char *label,const uint8_t *der,size_t der_length);

typedef struct
{
    uint8_t data[HASN1_FILE_PEM_BLOCK_MAX_LENGTH];
    size_t length;
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
    char header[HASN1_FILE_PEM_BLOCK_HEADER_MAX_LENGTH];
    size_t header_length;
    const uint8_t *password;
    size_t password_length;
    hasn1_file_pem_block_handler_t handler;
    void *usr;
    bool overflow;
    bool header_overflow;
    bool found;
    bool decrypt;
    bool error;
} hasn1_file_pem_block_reader_t;

static bool hasn1_file_pem_decrypt_pkcs8(hasn1_file_pem_block_reader_t *reader)
{
    uint8_t *plain = NULL;
    size_t plain_length = 0;
    if(!hpkcs8_decrypt(reader->data,reader->length,reader->password,reader->password_length,&plain,&plain_length))
    {
        if(plain != NULL)
        {
            hsecure_zero(plain,plain_length);
            hfree(plain);
        }
        return false;
    }
    bool ok = (plain_length > 1) && (plain[0] == 0x30) && (plain_length <= sizeof(reader->data));
    if(ok)
    {
        memcpy(reader->data,plain,plain_length);
        reader->length = plain_length;
    }
    hsecure_zero(plain,plain_length);
    hfree(plain);
    return ok;
}

static bool hasn1_file_pem_block_reader_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    hasn1_file_pem_block_reader_t *reader=(hasn1_file_pem_block_reader_t *)usr;
    if(event == HASN1_FILE_PEM_EVENT_BEGIN)
    {
        reader->length = 0;
        reader->overflow = false;
        reader->label[0] = '\0';
        reader->header_length = 0;
        reader->header_overflow = false;
        if(label != NULL)
        {
            size_t label_length = strlen(label);
            if(label_length > HASN1_FILE_PEM_LABEL_MAX_LENGTH)
            {
                label_length = HASN1_FILE_PEM_LABEL_MAX_LENGTH;
            }
            memcpy(reader->label,label,label_length);
            reader->label[label_length] = '\0';
        }
    }
    else if(event == HASN1_FILE_PEM_EVENT_HEADER)
    {
        if(reader->header_length+((reader->header_length > 0)?1:0)+length > sizeof(reader->header))
        {
            reader->header_overflow = true;
        }
        else if((data != NULL) && (length > 0))
        {
            if(reader->header_length > 0)
            {
                reader->header[reader->header_length++] = '\n';
            }
            memcpy(&reader->header[reader->header_length],data,length);
            reader->header_length += length;
        }
    }
    else if(event == HASN1_FILE_PEM_EVENT_DATA)
    {
        if(!reader->overflow)
        {
            if((data != NULL) && (length <= sizeof(reader->data)-reader->length))
            {
                memcpy(&reader->data[reader->length],data,length);
                reader->length += length;
            }
            else
            {
                reader->overflow = true;
            }
        }
    }
    else if(event == HASN1_FILE_PEM_EVENT_END)
    {
        if((!reader->overflow) && (reader->length > 0) && (reader->handler != NULL))
        {
            if(reader->decrypt)
            {
                if(reader->header_overflow)
                {
                    reader->error = true;
                    return false;
                }
                if(strcmp(reader->label,"ENCRYPTED PRIVATE KEY") == 0)
                {
                    if(!hasn1_file_pem_decrypt_pkcs8(reader))
                    {
                        reader->error = true;
                        return false;
                    }
                    strcpy(reader->label,"PRIVATE KEY");
                }
                else if(hasn1_file_pem_header_is_encrypted(reader->header,reader->header_length))
                {
                    if(!hasn1_file_pem_decrypt_traditional(reader->header,reader->header_length,reader->password,reader->password_length,reader->data,&reader->length))
                    {
                        reader->error = true;
                        return false;
                    }
                }
            }
            if(reader->handler(reader->usr,(reader->label[0] != '\0')?reader->label:NULL,reader->data,reader->length))
            {
                reader->found = true;
                return false;
            }
        }
    }
    return true;
}

static bool hasn1_file_pem_read_blocks_ex(const uint8_t *input,size_t input_length,hasn1_file_pem_block_handler_t handler,void *usr,bool *found,const uint8_t *password,size_t password_length)
{
    if((input == NULL) || (input_length == 0) || (handler == NULL) || (found == NULL))
    {
        return false;
    }
    hasn1_file_pem_block_reader_t reader;
    memset(&reader,0,sizeof(reader));
    reader.handler = handler;
    reader.usr = usr;
    reader.password = password;
    reader.password_length = password_length;
    reader.decrypt = (password != NULL);
    hasn1_file_pem_decode_context_t decoder;
    hasn1_file_pem_decode_init(&decoder,HASN1_FILE_PEM_MODE_AUTO,hasn1_file_pem_block_reader_callback,&reader);
    bool ret = hasn1_file_pem_decode_update(&decoder,input,input_length);
    if(ret)
    {
        ret = hasn1_file_pem_decode_finish(&decoder);
    }
    if(reader.error)
    {
        hsecure_zero(reader.data,sizeof(reader.data));
        hsecure_zero(reader.header,sizeof(reader.header));
        return false;
    }
    bool result = ret;
    if(reader.found)
    {
        *found = true;
        result = true;
    }
    else
    {
        *found = false;
    }
    hsecure_zero(reader.data,sizeof(reader.data));
    hsecure_zero(reader.header,sizeof(reader.header));
    return result;
}

static bool hasn1_file_pem_read_blocks(const uint8_t *input,size_t input_length,hasn1_file_pem_block_handler_t handler,void *usr,bool *found)
{
    return hasn1_file_pem_read_blocks_ex(input,input_length,handler,usr,found,NULL,0);
}

typedef bool (*hasn1_file_pem_object_handler_t)(void *usr,const hasn1_file_pem_object_t *object);

typedef struct
{
    hasn1_file_pem_object_handler_t handler;
    void *usr;
} hasn1_file_pem_object_dispatch_t;

static bool hasn1_file_pem_public_object_handler(void *usr,const char *label,const uint8_t *der,size_t der_length)
{
    static const char *labels[] =
    {
        "PUBLIC KEY",
        "RSA PUBLIC KEY",
        "CERTIFICATE",
        "X509 CERTIFICATE",
        "TRUSTED CERTIFICATE"
    };
    hasn1_file_pem_object_dispatch_t *dispatch=(hasn1_file_pem_object_dispatch_t *)usr;
    for(size_t i = 0; i < sizeof(labels)/sizeof(labels[0]); i++)
    {
        if((label != NULL) && (strcmp(label,labels[i]) != 0))
        {
            continue;
        }
        hasn1_file_pem_object_t object;
        if(hasn1_file_pem_parse_object(der,der_length,labels[i],&object,NULL,NULL))
        {
            if(object.type == HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE)
            {
                hasn1_file_pem_slice_t spki = object.data.certificate.subject_public_key_info;
                hasn1_file_pem_object_t public_key_object;
                if(hasn1_file_pem_parse_object(spki.data,spki.length,"PUBLIC KEY",&public_key_object,NULL,NULL))
                {
                    return dispatch->handler(dispatch->usr,&public_key_object);
                }
            }
            else
            {
                return dispatch->handler(dispatch->usr,&object);
            }
        }
    }
    return false;
}

static bool hasn1_file_pem_private_object_handler(void *usr,const char *label,const uint8_t *der,size_t der_length)
{
    static const char *labels[] =
    {
        "PRIVATE KEY",
        "RSA PRIVATE KEY",
        "EC PRIVATE KEY",
        "SM2 PRIVATE KEY",
        "DSA PRIVATE KEY"
    };
    hasn1_file_pem_object_dispatch_t *dispatch=(hasn1_file_pem_object_dispatch_t *)usr;
    for(size_t i = 0; i < sizeof(labels)/sizeof(labels[0]); i++)
    {
        if((label != NULL) && (strcmp(label,labels[i]) != 0))
        {
            continue;
        }
        hasn1_file_pem_object_t object;
        if(hasn1_file_pem_parse_object(der,der_length,labels[i],&object,NULL,NULL))
        {
            return dispatch->handler(dispatch->usr,&object);
        }
    }
    return false;
}

static bool hasn1_file_pem_read_public_object(const uint8_t *input,size_t input_length,hasn1_file_pem_object_handler_t handler,void *usr,bool *found)
{
    hasn1_file_pem_object_dispatch_t dispatch;
    dispatch.handler = handler;
    dispatch.usr = usr;
    return hasn1_file_pem_read_blocks(input,input_length,hasn1_file_pem_public_object_handler,&dispatch,found);
}

static bool hasn1_file_pem_read_private_object(const uint8_t *input,size_t input_length,hasn1_file_pem_object_handler_t handler,void *usr,bool *found)
{
    hasn1_file_pem_object_dispatch_t dispatch;
    dispatch.handler = handler;
    dispatch.usr = usr;
    return hasn1_file_pem_read_blocks(input,input_length,hasn1_file_pem_private_object_handler,&dispatch,found);
}

typedef struct
{
    uint8_t *der;
    size_t der_capacity;
    size_t der_length;
    char *label;
    size_t label_capacity;
} hasn1_file_pem_private_key_read_ex_result_t;

static bool hasn1_file_pem_private_key_read_ex_handler(void *usr,const char *label,const uint8_t *der,size_t der_length)
{
    static const char *labels[] =
    {
        "PRIVATE KEY",
        "RSA PRIVATE KEY",
        "EC PRIVATE KEY",
        "SM2 PRIVATE KEY",
        "DSA PRIVATE KEY",
        "ENCRYPTED PRIVATE KEY"
    };
    if((label == NULL) || (der == NULL) || (der_length == 0))
    {
        return false;
    }
    bool match = false;
    for(size_t i = 0; i < sizeof(labels)/sizeof(labels[0]); i++)
    {
        if(strcmp(label,labels[i]) == 0)
        {
            match = true;
            break;
        }
    }
    if(!match)
    {
        return false;
    }
    size_t label_length = strlen(label);
    hasn1_file_pem_private_key_read_ex_result_t *result=(hasn1_file_pem_private_key_read_ex_result_t *)usr;
    if((der_length > result->der_capacity) || (label_length+1 > result->label_capacity))
    {
        return false;
    }
    memcpy(result->der,der,der_length);
    memcpy(result->label,label,label_length);
    result->label[label_length] = '\0';
    result->der_length = der_length;
    return true;
}

bool hasn1_file_pem_private_key_read_ex(const uint8_t *pem,size_t pem_length,const uint8_t *password,size_t password_length,uint8_t *der,size_t der_capacity,size_t *der_length,char *label,size_t label_capacity)
{
    if((pem == NULL) || (pem_length == 0) || (der == NULL) || (der_length == NULL) || (label == NULL) || (label_capacity == 0))
    {
        return false;
    }
    hasn1_file_pem_private_key_read_ex_result_t result;
    memset(&result,0,sizeof(result));
    result.der = der;
    result.der_capacity = der_capacity;
    result.label = label;
    result.label_capacity = label_capacity;
    label[0] = '\0';
    bool found = false;
    if(!hasn1_file_pem_read_blocks_ex(pem,pem_length,hasn1_file_pem_private_key_read_ex_handler,&result,&found,password,password_length) || !found)
    {
        return false;
    }
    *der_length = result.der_length;
    return true;
}

static bool hasn1_file_pem_slice_integer_value(const hasn1_file_pem_slice_t *slice,uint8_t *value,size_t value_capacity,size_t *value_length)
{
    hasn1_file_pem_slice_t raw_value;
    if((slice == NULL) || (value == NULL) || (value_length == NULL) || !hasn1_file_pem_slice_value(slice,&raw_value))
    {
        return false;
    }
    if((raw_value.length == 0) || ((raw_value.data[0]&0x80)!=0))
    {
        return false;
    }
    if((raw_value.length>1) && (raw_value.data[0]==0) && ((raw_value.data[1]&0x80)==0))
    {
        return false;
    }
    size_t offset = ((raw_value.length>1) && (raw_value.data[0]==0))?1:0;
    size_t length = raw_value.length-offset;
    if((length == 0) || (length > value_capacity))
    {
        return false;
    }
    memcpy(value,&raw_value.data[offset],length);
    *value_length = length;
    return true;
}

typedef struct
{
    uint8_t modulus[HASN1_FILE_PEM_RSA_MAX_BYTES];
    size_t modulus_length;
    uint8_t public_exponent[HASN1_FILE_PEM_RSA_MAX_BYTES];
    size_t public_exponent_length;
    uint8_t private_exponent[HASN1_FILE_PEM_RSA_MAX_BYTES];
    size_t private_exponent_length;
} hasn1_file_pem_rsa_read_result_t;

static bool hasn1_file_pem_rsa_public_object_handler(void *usr,const hasn1_file_pem_object_t *object)
{
    hasn1_file_pem_rsa_read_result_t *result=(hasn1_file_pem_rsa_read_result_t *)usr;
    if(object->type == HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
    {
        if(object->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
        {
            return false;
        }
    }
    else if(object->type != HASN1_FILE_PEM_OBJECT_TYPE_RSA_PUBLIC_KEY)
    {
        return false;
    }
    return hasn1_file_pem_slice_integer_value(&object->data.rsa_public_key.modulus,result->modulus,sizeof(result->modulus),&result->modulus_length)
           && hasn1_file_pem_slice_integer_value(&object->data.rsa_public_key.public_exponent,result->public_exponent,sizeof(result->public_exponent),&result->public_exponent_length);
}

static bool hasn1_file_pem_rsa_private_object_handler(void *usr,const hasn1_file_pem_object_t *object)
{
    hasn1_file_pem_rsa_read_result_t *result=(hasn1_file_pem_rsa_read_result_t *)usr;
    if(object->type == HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
    {
        if(object->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
        {
            return false;
        }
    }
    else if(object->type != HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY)
    {
        return false;
    }
    return hasn1_file_pem_slice_integer_value(&object->data.rsa_private_key.modulus,result->modulus,sizeof(result->modulus),&result->modulus_length)
           && hasn1_file_pem_slice_integer_value(&object->data.rsa_private_key.private_exponent,result->private_exponent,sizeof(result->private_exponent),&result->private_exponent_length);
}

static bool hasn1_file_pem_read_rsa_public(const uint8_t *input,size_t input_length,hasn1_file_pem_rsa_read_result_t *result)
{
    memset(result,0,sizeof(*result));
    bool found = false;
    if(!hasn1_file_pem_read_public_object(input,input_length,hasn1_file_pem_rsa_public_object_handler,result,&found))
    {
        return false;
    }
    return found;
}

static bool hasn1_file_pem_read_rsa_private(const uint8_t *input,size_t input_length,hasn1_file_pem_rsa_read_result_t *result)
{
    memset(result,0,sizeof(*result));
    bool found = false;
    if(!hasn1_file_pem_read_private_object(input,input_length,hasn1_file_pem_rsa_private_object_handler,result,&found))
    {
        return false;
    }
    return found;
}

static bool hasn1_file_pem_encode_binary(hasn1_file_pem_callback_t callback,void *usr,const char *label,const uint8_t *data,size_t data_length)
{
    hasn1_file_pem_encode_context_t encoder;
    hasn1_file_pem_encode_init(&encoder,label,NULL,callback,usr);
    bool ok=hasn1_file_pem_encode_update(&encoder,data,data_length) && hasn1_file_pem_encode_finish(&encoder);
    hsecure_zero(&encoder,sizeof(encoder));
    return ok;
}

static bool hasn1_file_pem_build_rsa_public(const uint8_t *modulus,size_t modulus_length,const uint8_t *exponent,size_t exponent_length,uint8_t *der,size_t der_capacity,size_t *der_length)
{
    static const uint8_t rsa_oid[] = {0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
    uint8_t content[4+HASN1_FILE_PEM_RSA_MAX_BYTES*2];
    hasn1_file_pem_der_writer_t content_writer = {content,0,sizeof(content)};
    if(!hasn1_file_pem_der_writer_append_integer(&content_writer,modulus,modulus_length)
            || !hasn1_file_pem_der_writer_append_integer(&content_writer,exponent,exponent_length))
    {
        return false;
    }
    uint8_t rsa_public[8+sizeof(content)];
    hasn1_file_pem_der_writer_t rsa_public_writer = {rsa_public,0,sizeof(rsa_public)};
    if(!hasn1_file_pem_der_writer_append_sequence(&rsa_public_writer,content_writer.data,content_writer.length))
    {
        return false;
    }

    uint8_t algorithm_content[32];
    hasn1_file_pem_der_writer_t algorithm_content_writer = {algorithm_content,0,sizeof(algorithm_content)};
    if(!hasn1_file_pem_der_writer_append_oid(&algorithm_content_writer,rsa_oid,sizeof(rsa_oid))
            || !hasn1_file_pem_der_writer_append_null(&algorithm_content_writer))
    {
        return false;
    }
    uint8_t algorithm[40];
    hasn1_file_pem_der_writer_t algorithm_writer = {algorithm,0,sizeof(algorithm)};
    if(!hasn1_file_pem_der_writer_append_sequence(&algorithm_writer,algorithm_content_writer.data,algorithm_content_writer.length))
    {
        return false;
    }

    uint8_t bit_string_value[1+sizeof(rsa_public)];
    bit_string_value[0] = 0;
    memcpy(&bit_string_value[1],rsa_public,rsa_public_writer.length);

    uint8_t spki_content[64+sizeof(bit_string_value)];
    hasn1_file_pem_der_writer_t spki_content_writer = {spki_content,0,sizeof(spki_content)};
    if(!hasn1_file_pem_der_writer_append_raw(&spki_content_writer,algorithm_writer.data,algorithm_writer.length)
            || !hasn1_file_pem_der_writer_append_bit_string(&spki_content_writer,bit_string_value,1+rsa_public_writer.length))
    {
        return false;
    }

    hasn1_file_pem_der_writer_t der_writer = {der,0,der_capacity};
    if(!hasn1_file_pem_der_writer_append_sequence(&der_writer,spki_content_writer.data,spki_content_writer.length))
    {
        return false;
    }
    *der_length = der_writer.length;
    return true;
}

static bool hasn1_file_pem_build_rsa_private(const uint8_t *modulus,size_t modulus_length,const uint8_t *public_exponent,size_t public_exponent_length,const uint8_t *private_exponent,size_t private_exponent_length,uint8_t *der,size_t der_capacity,size_t *der_length)
{
    uint8_t zero[] = {0};
    uint8_t content[8+HASN1_FILE_PEM_RSA_MAX_BYTES*4];
    bool ok=false;
    hasn1_file_pem_der_writer_t content_writer = {content,0,sizeof(content)};
    if(hasn1_file_pem_der_writer_append_integer(&content_writer,zero,sizeof(zero))
            && hasn1_file_pem_der_writer_append_integer(&content_writer,modulus,modulus_length)
            && hasn1_file_pem_der_writer_append_integer(&content_writer,public_exponent,public_exponent_length)
            && hasn1_file_pem_der_writer_append_integer(&content_writer,private_exponent,private_exponent_length)
            && hasn1_file_pem_der_writer_append_integer(&content_writer,zero,sizeof(zero))
            && hasn1_file_pem_der_writer_append_integer(&content_writer,zero,sizeof(zero))
            && hasn1_file_pem_der_writer_append_integer(&content_writer,zero,sizeof(zero))
            && hasn1_file_pem_der_writer_append_integer(&content_writer,zero,sizeof(zero))
            && hasn1_file_pem_der_writer_append_integer(&content_writer,zero,sizeof(zero)))
    {
        hasn1_file_pem_der_writer_t der_writer = {der,0,der_capacity};
        if(hasn1_file_pem_der_writer_append_sequence(&der_writer,content_writer.data,content_writer.length))
        {
            *der_length = der_writer.length;
            ok=true;
        }
    }
    hsecure_zero(content,sizeof(content));
    return ok;
}

#define HASN1_FILE_PEM_RSA_READ_FUNCS(size) \
bool hasn1_file_pem_hrsa##size##_public_key_read(const uint8_t *pem,size_t pem_length,hrsa##size##_public_key_t *key) \
{ \
    if(key == NULL) \
    { \
        return false; \
    } \
    hasn1_file_pem_rsa_read_result_t result; \
    if(!hasn1_file_pem_read_rsa_public(pem,pem_length,&result)) \
    { \
        return false; \
    } \
    if((result.modulus_length > sizeof(key->n)) || (result.public_exponent_length > sizeof(key->e))) \
    { \
        return false; \
    } \
    hrsa##size##_public_key_load_n(key,result.modulus,result.modulus_length); \
    hrsa##size##_public_key_load_e(key,result.public_exponent,result.public_exponent_length); \
    return hrsa##size##_public_key_is_ok(key); \
} \
bool hasn1_file_pem_hrsa##size##_private_key_read(const uint8_t *pem,size_t pem_length,hrsa##size##_private_key_t *key) \
{ \
    if(key == NULL) \
    { \
        return false; \
    } \
    hasn1_file_pem_rsa_read_result_t result; \
    if(!hasn1_file_pem_read_rsa_private(pem,pem_length,&result)) \
    { \
        return false; \
    } \
    if((result.modulus_length > sizeof(key->n)) || (result.private_exponent_length > sizeof(key->d))) \
    { \
        return false; \
    } \
    hrsa##size##_private_key_load_n(key,result.modulus,result.modulus_length); \
    hrsa##size##_private_key_load_d(key,result.private_exponent,result.private_exponent_length); \
    return hrsa##size##_private_key_is_ok(key); \
} \
bool hasn1_file_pem_hrsa##size##_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa##size##_public_key_t *key) \
{ \
    if(key == NULL) \
    { \
        return false; \
    } \
    uint8_t modulus[HASN1_FILE_PEM_RSA_MAX_BYTES]; \
    uint8_t exponent[HASN1_FILE_PEM_RSA_MAX_BYTES]; \
    hrsa##size##_public_key_store_n(modulus,sizeof(key->n),key); \
    hrsa##size##_public_key_store_e(exponent,sizeof(key->e),key); \
    uint8_t der[HASN1_FILE_PEM_BLOCK_MAX_LENGTH]; \
    size_t der_length = 0; \
    return hasn1_file_pem_build_rsa_public(modulus,sizeof(key->n),exponent,sizeof(key->e),der,sizeof(der),&der_length) \
           && hasn1_file_pem_encode_binary(callback,usr,"PUBLIC KEY",der,der_length); \
} \
bool hasn1_file_pem_hrsa##size##_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa##size##_private_key_t *key,const hrsa##size##_public_key_t *public_key) \
{ \
    if(key == NULL) \
    { \
        return false; \
    } \
    uint8_t modulus[HASN1_FILE_PEM_RSA_MAX_BYTES]; \
    uint8_t private_exponent[HASN1_FILE_PEM_RSA_MAX_BYTES]; \
    uint8_t public_exponent[3] = {0x01,0x00,0x01}; \
    uint8_t der[HASN1_FILE_PEM_BLOCK_MAX_LENGTH]; \
    size_t der_length = 0; \
    hrsa##size##_private_key_store_n(modulus,sizeof(key->n),key); \
    hrsa##size##_private_key_store_d(private_exponent,sizeof(key->d),key); \
    bool ok = true; \
    if(public_key != NULL) \
    { \
        uint8_t exponent[HASN1_FILE_PEM_RSA_MAX_BYTES]; \
        hrsa##size##_public_key_store_e(exponent,sizeof(public_key->e),public_key); \
        memset(public_exponent,0,sizeof(public_exponent)); \
        size_t offset = 0; \
        while((offset < sizeof(public_key->e)) && (exponent[offset] == 0)) \
        { \
            offset++; \
        } \
        size_t exponent_length = sizeof(public_key->e)-offset; \
        if(exponent_length > sizeof(public_exponent)) \
        { \
            ok = false; \
        } \
        else \
        { \
            memcpy(public_exponent,&exponent[offset],exponent_length); \
        } \
        hsecure_zero(exponent,sizeof(exponent)); \
    } \
    if(ok) \
    { \
        ok = hasn1_file_pem_build_rsa_private(modulus,sizeof(key->n),public_exponent,3,private_exponent,sizeof(key->d),der,sizeof(der),&der_length) \
             && hasn1_file_pem_encode_binary(callback,usr,"RSA PRIVATE KEY",der,der_length); \
    } \
    hsecure_zero(der,sizeof(der)); \
    hsecure_zero(private_exponent,sizeof(private_exponent)); \
    hsecure_zero(public_exponent,sizeof(public_exponent)); \
    hsecure_zero(modulus,sizeof(modulus)); \
    return ok; \
}

HASN1_FILE_PEM_RSA_READ_FUNCS(1024)
HASN1_FILE_PEM_RSA_READ_FUNCS(2048)
HASN1_FILE_PEM_RSA_READ_FUNCS(3072)
HASN1_FILE_PEM_RSA_READ_FUNCS(4096)

#undef HASN1_FILE_PEM_RSA_READ_FUNCS

static bool hasn1_file_pem_algorithm_curve_is_p256(const hasn1_file_pem_slice_t *algorithm)
{
    static const uint8_t p256_oid[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    if((algorithm == NULL) || (algorithm->data == NULL) || (algorithm->length == 0))
    {
        return false;
    }
    hasn1_file_pem_cursor_t cursor = {algorithm->data,algorithm->length};
    hasn1_file_pem_tlv_t algorithm_tlv;
    if(!hasn1_file_pem_cursor_next(&cursor,&algorithm_tlv) || (cursor.length != 0))
    {
        return false;
    }
    hasn1_file_pem_cursor_t algorithm_cursor;
    if(!hasn1_file_pem_tlv_enter_sequence(&algorithm_tlv,&algorithm_cursor))
    {
        return false;
    }
    hasn1_file_pem_tlv_t oid;
    hasn1_file_pem_tlv_t parameters;
    if(!hasn1_file_pem_cursor_next(&algorithm_cursor,&oid) || !hasn1_file_pem_tlv_is_universal(&oid,HASN1_BER_TYPE_TAG_IDENTIFIER))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&algorithm_cursor,&parameters) || !hasn1_file_pem_tlv_is_universal(&parameters,HASN1_BER_TYPE_TAG_IDENTIFIER))
    {
        return false;
    }
    return (parameters.value_length == sizeof(p256_oid)) && (memcmp(parameters.value,p256_oid,sizeof(p256_oid)) == 0);
}

static bool hasn1_file_pem_ec_parameters_is_p256(const hasn1_file_pem_slice_t *parameters)
{
    static const uint8_t p256_oid[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    if((parameters == NULL) || (parameters->data == NULL) || (parameters->length == 0))
    {
        return true;
    }
    hasn1_file_pem_cursor_t cursor = {parameters->data,parameters->length};
    hasn1_file_pem_tlv_t oid;
    if(!hasn1_file_pem_cursor_next(&cursor,&oid) || (cursor.length != 0))
    {
        return false;
    }
    return hasn1_file_pem_tlv_is_universal(&oid,HASN1_BER_TYPE_TAG_IDENTIFIER)
           && (oid.value_length == sizeof(p256_oid)) && (memcmp(oid.value,p256_oid,sizeof(p256_oid)) == 0);
}

typedef struct
{
    uint8_t private_key[HECDSA256_PRIVATE_KEY_SIZE];
    uint8_t public_key[HECDSA256_PUBLIC_KEY_SIZE];
    bool private_key_found;
    bool public_key_found;
} hasn1_file_pem_ec_read_result_t;

static bool hasn1_file_pem_ec_private_object_handler(void *usr,const hasn1_file_pem_object_t *object)
{
    hasn1_file_pem_ec_read_result_t *result=(hasn1_file_pem_ec_read_result_t *)usr;
    hasn1_file_pem_slice_t private_key_slice;
    if(object->type == HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY)
    {
        if(!hasn1_file_pem_ec_parameters_is_p256(&object->data.ec_private_key.parameters))
        {
            return false;
        }
        private_key_slice = object->data.ec_private_key.private_key;
    }
    else if((object->type == HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
            && (object->data.pkey.algorithm_type == HASN1_FILE_PEM_PKEY_ALGORITHM_EC))
    {
        if(!hasn1_file_pem_algorithm_curve_is_p256(&object->data.pkey.algorithm))
        {
            return false;
        }
        hasn1_file_pem_slice_t inner_der;
        if(!hasn1_file_pem_slice_value(&object->data.pkey.private_key,&inner_der))
        {
            return false;
        }
        hasn1_file_pem_object_t inner_object;
        if(!hasn1_file_pem_parse_object(inner_der.data,inner_der.length,"EC PRIVATE KEY",&inner_object,NULL,NULL))
        {
            return false;
        }
        if(!hasn1_file_pem_ec_parameters_is_p256(&inner_object.data.ec_private_key.parameters))
        {
            return false;
        }
        private_key_slice = inner_object.data.ec_private_key.private_key;
    }
    else
    {
        return false;
    }

    hasn1_file_pem_slice_t raw_value;
    if(!hasn1_file_pem_slice_value(&private_key_slice,&raw_value) || (raw_value.length != HECDSA256_PRIVATE_KEY_SIZE))
    {
        return false;
    }
    memcpy(result->private_key,raw_value.data,HECDSA256_PRIVATE_KEY_SIZE);
    result->private_key_found = true;
    return true;
}

static bool hasn1_file_pem_ec_public_object_handler(void *usr,const hasn1_file_pem_object_t *object)
{
    hasn1_file_pem_ec_read_result_t *result=(hasn1_file_pem_ec_read_result_t *)usr;
    if((object->type != HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
            || (object->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_EC))
    {
        return false;
    }
    if(!hasn1_file_pem_algorithm_curve_is_p256(&object->data.pkey.algorithm))
    {
        return false;
    }
    hasn1_file_pem_slice_t raw_value;
    if(!hasn1_file_pem_slice_value(&object->data.pkey.public_key,&raw_value) || (raw_value.length < 2) || (raw_value.data[0] != 0))
    {
        return false;
    }
    const uint8_t *point = raw_value.data+1;
    size_t point_length = raw_value.length-1;
    if((point_length == HECDSA256_PUBLIC_KEY_SIZE) && ((point[0] == 0x02) || (point[0] == 0x03)))
    {
        memcpy(result->public_key,point,HECDSA256_PUBLIC_KEY_SIZE);
    }
    else if((point_length == (HECDSA256_PUBLIC_DECOMPRESS_KEY_SIZE+1)) && (point[0] == 0x04))
    {
        result->public_key[0] = (uint8_t)(0x02 | (point[point_length-1] & 0x01));
        memcpy(&result->public_key[1],&point[1],HECDSA256_BYTES);
    }
    else
    {
        return false;
    }
    result->public_key_found = true;
    return true;
}

static bool hasn1_file_pem_read_ec_private(const uint8_t *input,size_t input_length,hasn1_file_pem_ec_read_result_t *result)
{
    memset(result,0,sizeof(*result));
    bool found = false;
    if(!hasn1_file_pem_read_private_object(input,input_length,hasn1_file_pem_ec_private_object_handler,result,&found))
    {
        return false;
    }
    return found && result->private_key_found;
}

static bool hasn1_file_pem_read_ec_public(const uint8_t *input,size_t input_length,hasn1_file_pem_ec_read_result_t *result)
{
    memset(result,0,sizeof(*result));
    bool found = false;
    if(!hasn1_file_pem_read_public_object(input,input_length,hasn1_file_pem_ec_public_object_handler,result,&found))
    {
        return false;
    }
    return found && result->public_key_found;
}

static bool hasn1_file_pem_build_ec_private(const uint8_t *private_key,size_t private_key_length,uint8_t *der,size_t der_capacity,size_t *der_length)
{
    static const uint8_t p256_oid[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    uint8_t version[] = {1};
    uint8_t parameters[16];
    uint8_t content[128];
    bool ok=false;
    hasn1_file_pem_der_writer_t parameters_writer = {parameters,0,sizeof(parameters)};
    if(hasn1_file_pem_der_writer_append_oid(&parameters_writer,p256_oid,sizeof(p256_oid)))
    {
        hasn1_file_pem_der_writer_t content_writer = {content,0,sizeof(content)};
        if(hasn1_file_pem_der_writer_append_integer(&content_writer,version,sizeof(version))
                && hasn1_file_pem_der_writer_append_octet_string(&content_writer,private_key,private_key_length)
                && hasn1_file_pem_der_writer_append_context(&content_writer,0,true,parameters_writer.data,parameters_writer.length))
        {
            hasn1_file_pem_der_writer_t der_writer = {der,0,der_capacity};
            if(hasn1_file_pem_der_writer_append_sequence(&der_writer,content_writer.data,content_writer.length))
            {
                *der_length = der_writer.length;
                ok=true;
            }
        }
    }
    hsecure_zero(content,sizeof(content));
    return ok;
}

static bool hasn1_file_pem_build_ec_public(const uint8_t *public_key,size_t public_key_length,uint8_t *der,size_t der_capacity,size_t *der_length)
{
    static const uint8_t ec_oid[] = {0x2A,0x86,0x48,0xCE,0x3D,0x02,0x01};
    static const uint8_t p256_oid[] = {0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    uint8_t algorithm_content[32];
    hasn1_file_pem_der_writer_t algorithm_content_writer = {algorithm_content,0,sizeof(algorithm_content)};
    if(!hasn1_file_pem_der_writer_append_oid(&algorithm_content_writer,ec_oid,sizeof(ec_oid))
            || !hasn1_file_pem_der_writer_append_oid(&algorithm_content_writer,p256_oid,sizeof(p256_oid)))
    {
        return false;
    }
    uint8_t algorithm[48];
    hasn1_file_pem_der_writer_t algorithm_writer = {algorithm,0,sizeof(algorithm)};
    if(!hasn1_file_pem_der_writer_append_sequence(&algorithm_writer,algorithm_content_writer.data,algorithm_content_writer.length))
    {
        return false;
    }
    uint8_t bit_string_value[1+HECDSA256_PUBLIC_KEY_SIZE];
    bit_string_value[0] = 0;
    memcpy(&bit_string_value[1],public_key,public_key_length);
    uint8_t spki_content[128];
    hasn1_file_pem_der_writer_t spki_content_writer = {spki_content,0,sizeof(spki_content)};
    if(!hasn1_file_pem_der_writer_append_raw(&spki_content_writer,algorithm_writer.data,algorithm_writer.length)
            || !hasn1_file_pem_der_writer_append_bit_string(&spki_content_writer,bit_string_value,1+public_key_length))
    {
        return false;
    }
    hasn1_file_pem_der_writer_t der_writer = {der,0,der_capacity};
    if(!hasn1_file_pem_der_writer_append_sequence(&der_writer,spki_content_writer.data,spki_content_writer.length))
    {
        return false;
    }
    *der_length = der_writer.length;
    return true;
}

bool hasn1_file_pem_hecdsa256_public_key_read(const uint8_t *pem,size_t pem_length,hecdsa256_public_key_t key)
{
    if(key == NULL)
    {
        return false;
    }
    hasn1_file_pem_ec_read_result_t result;
    if(!hasn1_file_pem_read_ec_public(pem,pem_length,&result))
    {
        return false;
    }
    memcpy(key,result.public_key,HECDSA256_PUBLIC_KEY_SIZE);
    return true;
}

bool hasn1_file_pem_hecdsa256_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa256_public_key_t key)
{
    if(key == NULL)
    {
        return false;
    }
    uint8_t der[128];
    size_t der_length = 0;
    return hasn1_file_pem_build_ec_public(key,HECDSA256_PUBLIC_KEY_SIZE,der,sizeof(der),&der_length)
           && hasn1_file_pem_encode_binary(callback,usr,"PUBLIC KEY",der,der_length);
}

bool hasn1_file_pem_hecdsa256_private_key_read(const uint8_t *pem,size_t pem_length,hecdsa256_private_key_t key)
{
    if(key == NULL)
    {
        return false;
    }
    hasn1_file_pem_ec_read_result_t result;
    if(!hasn1_file_pem_read_ec_private(pem,pem_length,&result))
    {
        return false;
    }
    memcpy(key,result.private_key,HECDSA256_PRIVATE_KEY_SIZE);
    return true;
}

bool hasn1_file_pem_hecdsa256_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa256_private_key_t key)
{
    if(key == NULL)
    {
        return false;
    }
    uint8_t der[128];
    size_t der_length = 0;
    bool ok=hasn1_file_pem_build_ec_private(key,HECDSA256_PRIVATE_KEY_SIZE,der,sizeof(der),&der_length)
            && hasn1_file_pem_encode_binary(callback,usr,"EC PRIVATE KEY",der,der_length);
    hsecure_zero(der,sizeof(der));
    return ok;
}

typedef struct
{
    const uint8_t *curve_oid;
    size_t curve_oid_length;
    size_t private_key_length;
    size_t public_key_length;
    uint8_t private_key[66];
    uint8_t public_key[67];
    bool private_key_found;
    bool public_key_found;
} hasn1_file_pem_ec_any_read_result_t;

static bool hasn1_file_pem_algorithm_curve_is(const hasn1_file_pem_slice_t *algorithm,const uint8_t *curve_oid,size_t curve_oid_length)
{
    if((algorithm == NULL) || (algorithm->data == NULL) || (algorithm->length == 0))
    {
        return false;
    }
    hasn1_file_pem_cursor_t cursor = {algorithm->data,algorithm->length};
    hasn1_file_pem_tlv_t algorithm_tlv;
    if(!hasn1_file_pem_cursor_next(&cursor,&algorithm_tlv) || (cursor.length != 0))
    {
        return false;
    }
    hasn1_file_pem_cursor_t algorithm_cursor;
    if(!hasn1_file_pem_tlv_enter_sequence(&algorithm_tlv,&algorithm_cursor))
    {
        return false;
    }
    hasn1_file_pem_tlv_t oid;
    hasn1_file_pem_tlv_t parameters;
    if(!hasn1_file_pem_cursor_next(&algorithm_cursor,&oid) || !hasn1_file_pem_tlv_is_universal(&oid,HASN1_BER_TYPE_TAG_IDENTIFIER))
    {
        return false;
    }
    if(!hasn1_file_pem_cursor_next(&algorithm_cursor,&parameters) || !hasn1_file_pem_tlv_is_universal(&parameters,HASN1_BER_TYPE_TAG_IDENTIFIER))
    {
        return false;
    }
    return (parameters.value_length == curve_oid_length) && (memcmp(parameters.value,curve_oid,curve_oid_length) == 0);
}

static bool hasn1_file_pem_ec_parameters_is(const hasn1_file_pem_slice_t *parameters,const uint8_t *curve_oid,size_t curve_oid_length)
{
    if((parameters == NULL) || (parameters->data == NULL) || (parameters->length == 0))
    {
        return true;
    }
    hasn1_file_pem_cursor_t cursor = {parameters->data,parameters->length};
    hasn1_file_pem_tlv_t oid;
    if(!hasn1_file_pem_cursor_next(&cursor,&oid) || (cursor.length != 0))
    {
        return false;
    }
    return hasn1_file_pem_tlv_is_universal(&oid,HASN1_BER_TYPE_TAG_IDENTIFIER)
           && (oid.value_length == curve_oid_length) && (memcmp(oid.value,curve_oid,curve_oid_length) == 0);
}

static bool hasn1_file_pem_ec_any_private_handler(void *usr,const hasn1_file_pem_object_t *object)
{
    hasn1_file_pem_ec_any_read_result_t *result=(hasn1_file_pem_ec_any_read_result_t *)usr;
    hasn1_file_pem_slice_t private_key_slice;
    if(object->type == HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY)
    {
        if(!hasn1_file_pem_ec_parameters_is(&object->data.ec_private_key.parameters,result->curve_oid,result->curve_oid_length))
        {
            return false;
        }
        private_key_slice = object->data.ec_private_key.private_key;
    }
    else if((object->type == HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
            && (object->data.pkey.algorithm_type == HASN1_FILE_PEM_PKEY_ALGORITHM_EC))
    {
        if(!hasn1_file_pem_algorithm_curve_is(&object->data.pkey.algorithm,result->curve_oid,result->curve_oid_length))
        {
            return false;
        }
        hasn1_file_pem_slice_t inner_der;
        if(!hasn1_file_pem_slice_value(&object->data.pkey.private_key,&inner_der))
        {
            return false;
        }
        hasn1_file_pem_object_t inner_object;
        if(!hasn1_file_pem_parse_object(inner_der.data,inner_der.length,"EC PRIVATE KEY",&inner_object,NULL,NULL))
        {
            return false;
        }
        if(!hasn1_file_pem_ec_parameters_is(&inner_object.data.ec_private_key.parameters,result->curve_oid,result->curve_oid_length))
        {
            return false;
        }
        private_key_slice = inner_object.data.ec_private_key.private_key;
    }
    else
    {
        return false;
    }
    hasn1_file_pem_slice_t raw_value;
    if(!hasn1_file_pem_slice_value(&private_key_slice,&raw_value) || (raw_value.length != result->private_key_length))
    {
        return false;
    }
    memcpy(result->private_key,raw_value.data,result->private_key_length);
    result->private_key_found = true;
    return true;
}

static bool hasn1_file_pem_ec_any_public_handler(void *usr,const hasn1_file_pem_object_t *object)
{
    hasn1_file_pem_ec_any_read_result_t *result=(hasn1_file_pem_ec_any_read_result_t *)usr;
    if((object->type != HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
            || (object->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_EC))
    {
        return false;
    }
    if(!hasn1_file_pem_algorithm_curve_is(&object->data.pkey.algorithm,result->curve_oid,result->curve_oid_length))
    {
        return false;
    }
    hasn1_file_pem_slice_t raw_value;
    if(!hasn1_file_pem_slice_value(&object->data.pkey.public_key,&raw_value) || (raw_value.length < 2) || (raw_value.data[0] != 0))
    {
        return false;
    }
    const uint8_t *point = raw_value.data+1;
    size_t point_length = raw_value.length-1;
    if((point_length == result->public_key_length) && ((point[0] == 0x02) || (point[0] == 0x03)))
    {
        memcpy(result->public_key,point,result->public_key_length);
    }
    else if((point_length == 1+2*result->private_key_length) && (point[0] == 0x04))
    {
        result->public_key[0] = (uint8_t)(0x02 | (point[point_length-1] & 0x01));
        memcpy(&result->public_key[1],&point[1],result->private_key_length);
    }
    else
    {
        return false;
    }
    result->public_key_found = true;
    return true;
}

static bool hasn1_file_pem_read_ec_any(const uint8_t *pem,size_t pem_length,bool private_key,const uint8_t *curve_oid,size_t curve_oid_length,size_t private_key_length,size_t public_key_length,hasn1_file_pem_ec_any_read_result_t *result)
{
    memset(result,0,sizeof(*result));
    result->curve_oid = curve_oid;
    result->curve_oid_length = curve_oid_length;
    result->private_key_length = private_key_length;
    result->public_key_length = public_key_length;
    bool found = false;
    bool ret = private_key?hasn1_file_pem_read_private_object(pem,pem_length,hasn1_file_pem_ec_any_private_handler,result,&found)
               :hasn1_file_pem_read_public_object(pem,pem_length,hasn1_file_pem_ec_any_public_handler,result,&found);
    if(!ret || !found)
    {
        return false;
    }
    return private_key?result->private_key_found:result->public_key_found;
}

static bool hasn1_file_pem_build_ec_private_any(const uint8_t *private_key,size_t private_key_length,const uint8_t *curve_oid,size_t curve_oid_length,uint8_t *der,size_t der_capacity,size_t *der_length)
{
    uint8_t parameters[32];
    uint8_t version[] = {1};
    uint8_t content[192];
    bool ok=false;
    hasn1_file_pem_der_writer_t parameters_writer = {parameters,0,sizeof(parameters)};
    if(hasn1_file_pem_der_writer_append_oid(&parameters_writer,curve_oid,curve_oid_length))
    {
        hasn1_file_pem_der_writer_t content_writer = {content,0,sizeof(content)};
        if(hasn1_file_pem_der_writer_append_integer(&content_writer,version,sizeof(version))
                && hasn1_file_pem_der_writer_append_octet_string(&content_writer,private_key,private_key_length)
                && hasn1_file_pem_der_writer_append_context(&content_writer,0,true,parameters_writer.data,parameters_writer.length))
        {
            hasn1_file_pem_der_writer_t der_writer = {der,0,der_capacity};
            if(hasn1_file_pem_der_writer_append_sequence(&der_writer,content_writer.data,content_writer.length))
            {
                *der_length = der_writer.length;
                ok=true;
            }
        }
    }
    hsecure_zero(content,sizeof(content));
    return ok;
}

static bool hasn1_file_pem_build_ec_public_any(const uint8_t *public_key,size_t public_key_length,const uint8_t *curve_oid,size_t curve_oid_length,uint8_t *der,size_t der_capacity,size_t *der_length)
{
    static const uint8_t ec_oid[] = {0x2A,0x86,0x48,0xCE,0x3D,0x02,0x01};
    uint8_t algorithm_content[64];
    hasn1_file_pem_der_writer_t algorithm_content_writer = {algorithm_content,0,sizeof(algorithm_content)};
    if(!hasn1_file_pem_der_writer_append_oid(&algorithm_content_writer,ec_oid,sizeof(ec_oid))
            || !hasn1_file_pem_der_writer_append_oid(&algorithm_content_writer,curve_oid,curve_oid_length))
    {
        return false;
    }
    uint8_t algorithm[80];
    hasn1_file_pem_der_writer_t algorithm_writer = {algorithm,0,sizeof(algorithm)};
    if(!hasn1_file_pem_der_writer_append_sequence(&algorithm_writer,algorithm_content_writer.data,algorithm_content_writer.length))
    {
        return false;
    }
    uint8_t bit_string_value[1+67];
    bit_string_value[0] = 0;
    memcpy(&bit_string_value[1],public_key,public_key_length);
    uint8_t spki_content[192];
    hasn1_file_pem_der_writer_t spki_content_writer = {spki_content,0,sizeof(spki_content)};
    if(!hasn1_file_pem_der_writer_append_raw(&spki_content_writer,algorithm_writer.data,algorithm_writer.length)
            || !hasn1_file_pem_der_writer_append_bit_string(&spki_content_writer,bit_string_value,1+public_key_length))
    {
        return false;
    }
    hasn1_file_pem_der_writer_t der_writer = {der,0,der_capacity};
    if(!hasn1_file_pem_der_writer_append_sequence(&der_writer,spki_content_writer.data,spki_content_writer.length))
    {
        return false;
    }
    *der_length = der_writer.length;
    return true;
}

static const uint8_t hasn1_file_pem_oid_secp224r1[] = {0x2B,0x81,0x04,0x00,0x21};
static const uint8_t hasn1_file_pem_oid_secp384r1[] = {0x2B,0x81,0x04,0x00,0x22};
static const uint8_t hasn1_file_pem_oid_secp521r1[] = {0x2B,0x81,0x04,0x00,0x23};

#define HASN1_FILE_PEM_ECDSA_ANY_IMPL(prefix,bits,bytes,oid_name) \
bool hasn1_file_pem_##prefix##_public_key_read(const uint8_t *pem,size_t pem_length,hecdsa##bits##_public_key_t key) \
{ \
    if(key == NULL) return false; \
    hasn1_file_pem_ec_any_read_result_t result; \
    if(!hasn1_file_pem_read_ec_any(pem,pem_length,false,oid_name,sizeof(oid_name),bytes,bytes+1,&result)) return false; \
    memcpy(key,result.public_key,bytes+1); \
    return true; \
} \
bool hasn1_file_pem_##prefix##_private_key_read(const uint8_t *pem,size_t pem_length,hecdsa##bits##_private_key_t key) \
{ \
    if(key == NULL) return false; \
    hasn1_file_pem_ec_any_read_result_t result; \
    if(!hasn1_file_pem_read_ec_any(pem,pem_length,true,oid_name,sizeof(oid_name),bytes,bytes+1,&result)) return false; \
    memcpy(key,result.private_key,bytes); \
    return true; \
} \
bool hasn1_file_pem_##prefix##_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa##bits##_public_key_t key) \
{ \
    if(key == NULL) return false; \
    uint8_t der[192]; size_t der_length = 0; \
    return hasn1_file_pem_build_ec_public_any(key,bytes+1,oid_name,sizeof(oid_name),der,sizeof(der),&der_length) \
           && hasn1_file_pem_encode_binary(callback,usr,"PUBLIC KEY",der,der_length); \
} \
bool hasn1_file_pem_##prefix##_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa##bits##_private_key_t key) \
{ \
    if(key == NULL) return false; \
    uint8_t der[192]; size_t der_length = 0; \
    bool ok=hasn1_file_pem_build_ec_private_any(key,bytes,oid_name,sizeof(oid_name),der,sizeof(der),&der_length) \
            && hasn1_file_pem_encode_binary(callback,usr,"EC PRIVATE KEY",der,der_length); \
    hsecure_zero(der,sizeof(der)); \
    return ok; \
}

HASN1_FILE_PEM_ECDSA_ANY_IMPL(hecdsa224,224,28,hasn1_file_pem_oid_secp224r1)
HASN1_FILE_PEM_ECDSA_ANY_IMPL(hecdsa384,384,48,hasn1_file_pem_oid_secp384r1)
HASN1_FILE_PEM_ECDSA_ANY_IMPL(hecdsa521,521,66,hasn1_file_pem_oid_secp521r1)

#undef HASN1_FILE_PEM_ECDSA_ANY_IMPL

static bool hasn1_file_pem_ec_parameters_is_sm2(const hasn1_file_pem_slice_t *parameters)
{
    static const uint8_t sm2_oid[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x82,0x2D};
    if((parameters == NULL) || (parameters->data == NULL) || (parameters->length == 0))
    {
        return true;
    }
    hasn1_file_pem_cursor_t cursor = {parameters->data,parameters->length};
    hasn1_file_pem_tlv_t oid;
    if(!hasn1_file_pem_cursor_next(&cursor,&oid) || (cursor.length != 0))
    {
        return false;
    }
    return hasn1_file_pem_tlv_is_universal(&oid,HASN1_BER_TYPE_TAG_IDENTIFIER)
           && (oid.value_length == sizeof(sm2_oid)) && (memcmp(oid.value,sm2_oid,sizeof(sm2_oid)) == 0);
}

typedef struct
{
    uint8_t private_key[HSM2_PRIVATE_KEY_SIZE];
    uint8_t public_key[HSM2_PUBLIC_KEY_SIZE];
    bool private_key_found;
    bool public_key_found;
} hasn1_file_pem_sm2_read_result_t;

static bool hasn1_file_pem_sm2_private_object_handler(void *usr,const hasn1_file_pem_object_t *object)
{
    hasn1_file_pem_sm2_read_result_t *result=(hasn1_file_pem_sm2_read_result_t *)usr;
    hasn1_file_pem_slice_t private_key_slice;
    if(object->type == HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY)
    {
        if(!hasn1_file_pem_ec_parameters_is_sm2(&object->data.ec_private_key.parameters))
        {
            return false;
        }
        private_key_slice = object->data.ec_private_key.private_key;
    }
    else if((object->type == HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
            && (object->data.pkey.algorithm_type == HASN1_FILE_PEM_PKEY_ALGORITHM_SM2))
    {
        hasn1_file_pem_slice_t inner_der;
        if(!hasn1_file_pem_slice_value(&object->data.pkey.private_key,&inner_der))
        {
            return false;
        }
        hasn1_file_pem_object_t inner_object;
        if(!hasn1_file_pem_parse_object(inner_der.data,inner_der.length,"EC PRIVATE KEY",&inner_object,NULL,NULL))
        {
            return false;
        }
        if(!hasn1_file_pem_ec_parameters_is_sm2(&inner_object.data.ec_private_key.parameters))
        {
            return false;
        }
        private_key_slice = inner_object.data.ec_private_key.private_key;
    }
    else
    {
        return false;
    }

    hasn1_file_pem_slice_t raw_value;
    if(!hasn1_file_pem_slice_value(&private_key_slice,&raw_value) || (raw_value.length != HSM2_PRIVATE_KEY_SIZE))
    {
        return false;
    }
    memcpy(result->private_key,raw_value.data,HSM2_PRIVATE_KEY_SIZE);
    result->private_key_found = true;
    return true;
}

static bool hasn1_file_pem_sm2_public_object_handler(void *usr,const hasn1_file_pem_object_t *object)
{
    hasn1_file_pem_sm2_read_result_t *result=(hasn1_file_pem_sm2_read_result_t *)usr;
    if((object->type != HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
            || (object->data.pkey.algorithm_type != HASN1_FILE_PEM_PKEY_ALGORITHM_SM2))
    {
        return false;
    }
    hasn1_file_pem_slice_t raw_value;
    if(!hasn1_file_pem_slice_value(&object->data.pkey.public_key,&raw_value) || (raw_value.length < 2) || (raw_value.data[0] != 0))
    {
        return false;
    }
    if((raw_value.length-1 != HSM2_PUBLIC_KEY_SIZE) || (raw_value.data[1] != 0x04))
    {
        return false;
    }
    memcpy(result->public_key,&raw_value.data[1],HSM2_PUBLIC_KEY_SIZE);
    result->public_key_found = true;
    return true;
}

static bool hasn1_file_pem_read_sm2_private(const uint8_t *input,size_t input_length,hasn1_file_pem_sm2_read_result_t *result)
{
    memset(result,0,sizeof(*result));
    bool found = false;
    if(!hasn1_file_pem_read_private_object(input,input_length,hasn1_file_pem_sm2_private_object_handler,result,&found))
    {
        return false;
    }
    return found && result->private_key_found;
}

static bool hasn1_file_pem_read_sm2_public(const uint8_t *input,size_t input_length,hasn1_file_pem_sm2_read_result_t *result)
{
    memset(result,0,sizeof(*result));
    bool found = false;
    if(!hasn1_file_pem_read_public_object(input,input_length,hasn1_file_pem_sm2_public_object_handler,result,&found))
    {
        return false;
    }
    return found && result->public_key_found;
}

static bool hasn1_file_pem_build_sm2_private(const uint8_t *private_key,size_t private_key_length,uint8_t *der,size_t der_capacity,size_t *der_length)
{
    static const uint8_t sm2_oid[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x82,0x2D};
    uint8_t public_key[HSM2_PUBLIC_KEY_SIZE];
    uint8_t version[] = {1};
    uint8_t parameters[16];
    uint8_t bit_string_value[1+HSM2_PUBLIC_KEY_SIZE];
    uint8_t bit_string[96];
    uint8_t content[192];
    bool ok=false;
    hasn1_file_pem_der_writer_t parameters_writer = {parameters,0,sizeof(parameters)};
    if(hasn1_file_pem_der_writer_append_oid(&parameters_writer,sm2_oid,sizeof(sm2_oid))
            && hsm2_public_key_from_private(&hsm2_curve_sm2,public_key,private_key))
    {
        bit_string_value[0] = 0;
        memcpy(&bit_string_value[1],public_key,HSM2_PUBLIC_KEY_SIZE);
        hasn1_file_pem_der_writer_t bit_string_writer = {bit_string,0,sizeof(bit_string)};
        if(hasn1_file_pem_der_writer_append_bit_string(&bit_string_writer,bit_string_value,sizeof(bit_string_value)))
        {
            hasn1_file_pem_der_writer_t content_writer = {content,0,sizeof(content)};
            if(hasn1_file_pem_der_writer_append_integer(&content_writer,version,sizeof(version))
                    && hasn1_file_pem_der_writer_append_octet_string(&content_writer,private_key,private_key_length)
                    && hasn1_file_pem_der_writer_append_context(&content_writer,0,true,parameters_writer.data,parameters_writer.length)
                    && hasn1_file_pem_der_writer_append_context(&content_writer,1,true,bit_string_writer.data,bit_string_writer.length))
            {
                hasn1_file_pem_der_writer_t der_writer = {der,0,der_capacity};
                if(hasn1_file_pem_der_writer_append_sequence(&der_writer,content_writer.data,content_writer.length))
                {
                    *der_length = der_writer.length;
                    ok=true;
                }
            }
        }
        hsecure_zero(bit_string_value,sizeof(bit_string_value));
        hsecure_zero(bit_string,sizeof(bit_string));
    }
    hsecure_zero(content,sizeof(content));
    hsecure_zero(parameters,sizeof(parameters));
    hsecure_zero(public_key,sizeof(public_key));
    return ok;
}

static bool hasn1_file_pem_build_sm2_public(const uint8_t *public_key,size_t public_key_length,uint8_t *der,size_t der_capacity,size_t *der_length)
{
    static const uint8_t ec_oid[] = {0x2A,0x86,0x48,0xCE,0x3D,0x02,0x01};
    static const uint8_t sm2_oid[] = {0x2A,0x81,0x1C,0xCF,0x55,0x01,0x82,0x2D};
    uint8_t algorithm_content[32];
    hasn1_file_pem_der_writer_t algorithm_content_writer = {algorithm_content,0,sizeof(algorithm_content)};
    if(!hasn1_file_pem_der_writer_append_oid(&algorithm_content_writer,ec_oid,sizeof(ec_oid))
            || !hasn1_file_pem_der_writer_append_oid(&algorithm_content_writer,sm2_oid,sizeof(sm2_oid)))
    {
        return false;
    }
    uint8_t algorithm[48];
    hasn1_file_pem_der_writer_t algorithm_writer = {algorithm,0,sizeof(algorithm)};
    if(!hasn1_file_pem_der_writer_append_sequence(&algorithm_writer,algorithm_content_writer.data,algorithm_content_writer.length))
    {
        return false;
    }
    uint8_t bit_string_value[1+HSM2_PUBLIC_KEY_SIZE];
    bit_string_value[0] = 0;
    memcpy(&bit_string_value[1],public_key,public_key_length);
    uint8_t spki_content[192];
    hasn1_file_pem_der_writer_t spki_content_writer = {spki_content,0,sizeof(spki_content)};
    if(!hasn1_file_pem_der_writer_append_raw(&spki_content_writer,algorithm_writer.data,algorithm_writer.length)
            || !hasn1_file_pem_der_writer_append_bit_string(&spki_content_writer,bit_string_value,1+public_key_length))
    {
        return false;
    }
    hasn1_file_pem_der_writer_t der_writer = {der,0,der_capacity};
    if(!hasn1_file_pem_der_writer_append_sequence(&der_writer,spki_content_writer.data,spki_content_writer.length))
    {
        return false;
    }
    *der_length = der_writer.length;
    return true;
}

bool hasn1_file_pem_hsm2_public_key_read(const uint8_t *pem,size_t pem_length,hsm2_public_key_t key)
{
    if(key == NULL)
    {
        return false;
    }
    hasn1_file_pem_sm2_read_result_t result;
    if(!hasn1_file_pem_read_sm2_public(pem,pem_length,&result))
    {
        return false;
    }
    memcpy(key,result.public_key,HSM2_PUBLIC_KEY_SIZE);
    return true;
}

bool hasn1_file_pem_hsm2_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hsm2_public_key_t key)
{
    if(key == NULL)
    {
        return false;
    }
    uint8_t der[192];
    size_t der_length = 0;
    return hasn1_file_pem_build_sm2_public(key,HSM2_PUBLIC_KEY_SIZE,der,sizeof(der),&der_length)
           && hasn1_file_pem_encode_binary(callback,usr,"PUBLIC KEY",der,der_length);
}

bool hasn1_file_pem_hsm2_private_key_read(const uint8_t *pem,size_t pem_length,hsm2_private_key_t key)
{
    if(key == NULL)
    {
        return false;
    }
    hasn1_file_pem_sm2_read_result_t result;
    if(!hasn1_file_pem_read_sm2_private(pem,pem_length,&result))
    {
        return false;
    }
    memcpy(key,result.private_key,HSM2_PRIVATE_KEY_SIZE);
    return true;
}

bool hasn1_file_pem_hsm2_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hsm2_private_key_t key)
{
    if(key == NULL)
    {
        return false;
    }
    uint8_t der[192];
    size_t der_length = 0;
    bool ok=hasn1_file_pem_build_sm2_private(key,HSM2_PRIVATE_KEY_SIZE,der,sizeof(der),&der_length)
            && hasn1_file_pem_encode_binary(callback,usr,"EC PRIVATE KEY",der,der_length);
    hsecure_zero(der,sizeof(der));
    return ok;
}

typedef struct
{
    uint8_t key[HSM4_BLOCK_SIZE];
    bool found;
} hasn1_file_pem_sm4_read_result_t;

static bool hasn1_file_pem_sm4_block_handler(void *usr,const char *label,const uint8_t *der,size_t der_length)
{
    (void)label;
    hasn1_file_pem_sm4_read_result_t *result=(hasn1_file_pem_sm4_read_result_t *)usr;
    if(der_length != HSM4_BLOCK_SIZE)
    {
        return false;
    }
    memcpy(result->key,der,HSM4_BLOCK_SIZE);
    result->found = true;
    return true;
}

bool hasn1_file_pem_hsm4_key_read(const uint8_t *pem,size_t pem_length,hsm4_key_t *encrypt_key,hsm4_key_t *decrypt_key)
{
    hasn1_file_pem_sm4_read_result_t result;
    memset(&result,0,sizeof(result));
    bool found = false;
    if(!hasn1_file_pem_read_blocks(pem,pem_length,hasn1_file_pem_sm4_block_handler,&result,&found) || !found)
    {
        return false;
    }
    if(encrypt_key != NULL)
    {
        hsm4_set_encrypt_key(result.key,encrypt_key);
    }
    if(decrypt_key != NULL)
    {
        hsm4_set_decrypt_key(result.key,decrypt_key);
    }
    return (encrypt_key != NULL) || (decrypt_key != NULL);
}

bool hasn1_file_pem_hsm4_key_write(hasn1_file_pem_callback_t callback,void *usr,const hsm4_key_t *key)
{
    if(key == NULL)
    {
        return false;
    }
    return hasn1_file_pem_encode_binary(callback,usr,"SM4 KEY",key->user_key,HSM4_BLOCK_SIZE);
}
