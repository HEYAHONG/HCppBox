/*
 * hasn1_file_pem 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "hbox.h"
#ifdef HBOX_UNITTEST_WITH_RC
#include "hrc.h"
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    return RCGetHandle(name);
}
static size_t hbox_unittest_resource_size(const char *name)
{
    return RCGetSize(name);
}
#else
/* 不依赖hrc资源组件:缺少资源时返回NULL */
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    (void)name;
    return NULL;
}
static size_t hbox_unittest_resource_size(const char *name)
{
    (void)name;
    return 0;
}
#endif

static const char pem_trad_aes256[]=R"PEM(-----BEGIN RSA PRIVATE KEY-----
Proc-Type: 4,ENCRYPTED
DEK-Info: AES-256-CBC,68A18A33F9F3B34C80938D9054D1F2A1

1TPm3C6PL2F+2yW7bkgXSR0Z1L796PnDaJOuUq/U8WeddIB7MQUVro4CB+aQPRbK
ZGkqi9nRzmsZcuUrouOYgcYUyllffCy28OpEz675fjyCvYLcm8VmiDrY2kvkVscU
WAg1cYEaD2qjTXckG+osZGXn7GVt5Vx4sxv8q0YSM0D96AUdSr9nMEs9vzx4vEWF
Wr4geDxAn4avqCSVBA0jdV0AsUNc3Gq6j5Yn32FfpaSeIZtqAM++LEyJRfA/Fuvi
Ai+908sng4V12RV/MRXPGhLl/ZkYNomQcLhFz+vmteInm184ldeF4Uzyu4qxoO77
DFbwpIFV1VwDF0zx4hc3yWdQmIkMYieADA35e1ItE0r2JZ63WcWhkDLE0MZy1NDL
s68eqc2TQwq47GNrcbBGq3sG8yfjctDqGtFP3A0CS3Ti2Xmo6eDEqPx6OY3lw6Kv
Fyi46STOAmY8hS14KexRqL+KpbSizDV1+8DtLfP88PlWjzNHBvs8TqCEFaVng7dA
//hi3RYVGB4UKN1R/r0YUrVwGdBGs9TjZiXeQT9M+DHLhQepDo1i9wTUa0OHq2WP
00UvaJFksSu3zWC3bGspXoAA5SBArAo4mXaTo0Xg4zv9Z/Eh8b+HbekcEYc3gRdi
UNdZtPJyG/fLym8/3ik/5/Mb1IMunTT8KhmSnILb4UFC8EjNgPPomw4MYcLJgYbZ
mylREpySkuBvRgnmPVWe4/7wew9jK35ThdsJJR+yp20SXYgh3hLnS2dilNPLVBzT
8twRM/LSHtWnHID8AKx5gEREkyEdLIU2bSt7mNqHlfwxWJlFGRAiicsmIrsnEIrg
-----END RSA PRIVATE KEY-----
)PEM";
static const char pem_trad_aes128[]=R"PEM(-----BEGIN RSA PRIVATE KEY-----
Proc-Type: 4,ENCRYPTED
DEK-Info: AES-128-CBC,56137641B7334CE6270953453A08FA48

HMpAbGzgm/SAczDrD7AZvCZQVuELYt+2dEFpIsqa5JvnaIwQQJyl0DmSn+6fwd34
jczfxU+l4u1UYsZQ2Ci3heba5LCTNJEeX6dTh/ChTG3Ltyu4KaIv32lH7nKtn1P0
rufnPpn2ufMIlHWMr51dt4tn5j2vDNNx7ziJz5MDdbvqUHm1Y+pk7MXq75DR/nn1
tS8tgnCLJ1WaLrgL61girAJcFBua3TFGZMB4i85K1zzy6KtHhzKrT7RmNXjRqgRJ
UcfFp96D++uQ03pl6iWJpO8T2UC2XO4j1pGJI9Yc0iDX+QPixaOsgPcPoIdGMqw+
HasYdpRLpGbhUEqzzb8FaPVoOn9qVIVBoOxPNBvjrGz27L15oxsuayahqbMXXlUe
Zmj6e6hsY1hHFnng3y6q81uAlDZ2bQcaRnQ8C8ostcl1VHGv/DaiEVPMuXs6Y5zS
V685VjPqt3bIlRuo6y6Zx1441dKYvb8bQcHOvwDUQSMe/mDzH4Cvgy75SIGgyyQw
jM/EzuTCzro0NHY+Zw1VJi+r0cUkdb9gEieLrNoM2VkNW7BWr+BS6rkZbc2AT5vD
8iFFKvBuTCyx89R35C4z6numq3aLxBolV/1UIGSFDLZu5fiAfwjYPt5Yma1L+kCq
6Y1Ict+xqZiP12CcRLOmhbweVq/kyb22wlbfLoiqCcg+AeW16hQqY2fi8ovr8RbE
BdoVPS41UjxSNgjEe+s34DqKnk0I6D9h+SRoC+9nqlfgAQ0vGoI4s/6ewKo+Fq9A
sztEkAe5JjdGWuzAIGte0trRGl6WyLMJFLExlRWwlaprd8HVywiB1IrgshogxqUK
-----END RSA PRIVATE KEY-----
)PEM";
static const char pem_trad_des3[]=R"PEM(-----BEGIN RSA PRIVATE KEY-----
Proc-Type: 4,ENCRYPTED
DEK-Info: DES-EDE3-CBC,C65023A1E4C2C1FF

w32ocI7uMMcL73EWrs/FSgyO1bTE4zUOdsMpdx6Y/CIFc2w37585/Ik7loeV+4Qt
xpdUnVqYYhdNQnTihrPfEzCl8srwUXaqRSXGMrvap17gluNidoEqslRRNZBOtJ6t
T4AtFpUYhbnL9dMlBiwzlYDEd5Bqdq0XEwY0a68NORxAIahjzTfdeplKtvR7s1Gr
7nepQ3dn8oS1G6ied6SflxnEpE99RykpDDafFBoP1yUHER2b2Xr0J6FlB4+/sp+A
Sli6eb0fgIodOToRSzo7mI90P9XEFd+9RNYOTP+tGZ2Vxtq4jd51obxl8PKy2pmg
kqmV+MFrW66iOQg+1QnND01m05lF97AvQLSHnNBOGHwmlKZJZDy/RyQaihSyDKNT
psT4x5R0VRxNt5ATMzpxpIummuBgRAeRugDc21MN+ZQcLNQrjBhyu2LLqEbUpjnI
/HgIepY8F70XrcyygiGfQ/8TuPoq7zbQBqT64B1u3QTKMJ0FH0dz8eDAHz4S4js4
P2DbN00koiTvg6bVPCF9k0Nz2yAaTDIW//locWV28rYWJYmcn/FZ2YmPEICGFlmA
AOTWhjP5/d23iIKW1tRoKuXx5tkjRG+5pn9SHM2XrJVP5+J1MIq5QFxcH/LeZids
0QmkxTUSryL514BZPWI3bZMJoaqRomO46ORVJNklor1GXOz36SWspDi91ek08XEf
IoIAGH2/RYqAauKhcvfOigsDR0SJENYXCyZ6gIR1LHnTaTS37GIoFkp+NZKNRi9A
roRteKSu0Jb7wqIWkFl6Klh5UyYduBRALs5K05fgiBDsWVveEQqu+w==
-----END RSA PRIVATE KEY-----
)PEM";
static const char pem_pkcs8_aes256[]=R"PEM(-----BEGIN ENCRYPTED PRIVATE KEY-----
MIIC5TBfBgkqhkiG9w0BBQ0wUjAxBgkqhkiG9w0BBQwwJAQQr8MyzcoR29f+8Lh7
Io+7VgICCAAwDAYIKoZIhvcNAgkFADAdBglghkgBZQMEASoEEDMdQIurIl8dM8D1
nTtTGqYEggKA5E+qQGLYYN/ROdLWfbvUhjRd0w7zzTtG2K6yWD3IxEWvLAQnwSGv
j4x6ObNMfr4YpBgmOBlBLcW3lIIZ0Tlr2FmIe/1Icwj2nkTR2c9CmIwZ2JAvhBC+
kdBycP2C1D8/jsShJ87kVUj6f10mfd4T21hluIgTcP77Sdp428lIBm97Pn7IzY26
1lBgG3eRLodEYEVx35F1vgao1r8pe2AXgkl/mZ6OB9Q7ljkJJVGlyjAVqgS93Tia
70p62PXMup1h2vnjjRjqAo1iuqOscAjJ4fKKgF3L1b3jrR5lgKxiWLUa4QxRPNBR
VqtHhGBbjvoNq56WQXoQRsZSpCnybqpGq/Gs7NWzViYjpSYELi6QpZfZ293B//8m
pX7gZMs2hWVmVi5c7MafDeTWRd54qd4YS1hbEXVIwiI+kr9yXFMvXoN4X/EGXk5X
uK6MVhcUQ3unBBkK2FxOGAPe6NX9hVXQPFo6TpkRT4vrRtLDs16ee2RB62ENRxHV
VhZICXKLv/1g1rCJ98EtwzAablUI+3Gq/Kopu+Rl8kf36KhgEr1V/YQiTc5ubHiQ
N77y2L6lTpIATx1CMMGINZw9TLnPhwuGBWDZF+/+/hHwlnD7UiYkxGFiGw9hm/cJ
+oRSH+26KETPG2BLD+5VS5hsMWf6G5NeOFEbKkvvBottXzXVye8qieDauo5Xv2Yw
r/OhTpInJ/1/mq6VXaadhm//cPHZ8+zuv/78zpYFSndgAsZCzGllmXIs3dCVhbHB
N4OhvP5FeHFBNTGk/acsCR5JtIEWePJ/UiIImGbB8N7voeDP0EnzT0sb/OwOe3DV
TWD86GMYkjURp+ge89/6ozwgNs2bqwoTQg==
-----END ENCRYPTED PRIVATE KEY-----
)PEM";

static const uint8_t trad_plain_sha256[]=
{
    0x32,0x63,0x2B,0xD9,0x08,0x69,0x71,0xC5,0xC4,0x4D,0x1A,0x29,0x34,0x97,0x70,0x81,0xD7,0x91,0xD1,0x29,0xA3,0xC6,0xDF,0x16,0xB7,0xA6,0x9A,0x70,0xD7,0x71,0x53,0xC3
};

static const uint8_t pkcs8_plain_sha256[]=
{
    0xB8,0x18,0x1F,0xFF,0x8C,0x2A,0x33,0x94,0x12,0x73,0x9B,0x60,0xF5,0x5E,0x3A,0x57,0x2A,0x5E,0x2B,0x65,0x20,0xAE,0xE7,0x8D,0x55,0x0D,0x7D,0x07,0x4B,0x47,0x73,0x5C
};

typedef struct
{
    std::string label;
    std::vector<uint8_t> data;
} hasn1_file_pem_block_t;

typedef std::vector<hasn1_file_pem_block_t> hasn1_file_pem_blocks_t;

static bool hasn1_file_pem_test_decode_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    hasn1_file_pem_blocks_t *blocks=(hasn1_file_pem_blocks_t *)usr;
    if(event==HASN1_FILE_PEM_EVENT_BEGIN)
    {
        hasn1_file_pem_block_t block;
        if(label!=NULL)
        {
            block.label=label;
        }
        blocks->push_back(block);
    }
    else if(event==HASN1_FILE_PEM_EVENT_DATA)
    {
        if(blocks->empty() || data==NULL)
        {
            return false;
        }
        blocks->back().data.insert(blocks->back().data.end(),data,data+length);
    }
    else if(event==HASN1_FILE_PEM_EVENT_END)
    {
        if(blocks->empty())
        {
            return false;
        }
    }
    return true;
}

static bool hasn1_file_pem_test_text_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    (void)event;
    (void)label;
    std::string *text=(std::string *)usr;
    if(data!=NULL)
    {
        text->append((const char *)data,length);
    }
    return true;
}

static bool hasn1_file_pem_test_decode(const uint8_t *data,size_t data_length,hasn1_file_pem_mode_t mode,size_t chunk_size,hasn1_file_pem_blocks_t &blocks)
{
    blocks.clear();
    hasn1_file_pem_decode_context_t decoder;
    hasn1_file_pem_decode_init(&decoder,mode,hasn1_file_pem_test_decode_callback,&blocks);
    for(size_t i=0; i<data_length;)
    {
        size_t current_length=(data_length-i<chunk_size)?(data_length-i):chunk_size;
        if(!hasn1_file_pem_decode_update(&decoder,data+i,current_length))
        {
            return false;
        }
        i+=current_length;
    }
    return hasn1_file_pem_decode_finish(&decoder);
}

static bool hasn1_file_pem_test_encode(const std::vector<uint8_t> &data,const char *label,const char *header,size_t chunk_size,std::string &text)
{
    text.clear();
    hasn1_file_pem_encode_context_t encoder;
    hasn1_file_pem_encode_init(&encoder,label,header,hasn1_file_pem_test_text_callback,&text);
    for(size_t i=0; i<data.size();)
    {
        size_t current_length=(data.size()-i<chunk_size)?(data.size()-i):chunk_size;
        if(!hasn1_file_pem_encode_update(&encoder,data.data()+i,current_length))
        {
            return false;
        }
        i+=current_length;
    }
    return hasn1_file_pem_encode_finish(&encoder);
}

static bool hasn1_file_pem_test_b64(void)
{
    const char *raw[]=
    {
        "hello world",
        "a very ooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooong input"
    };
    const char *encoded[]=
    {
        "aGVsbG8gd29ybGQ=",
        "YSB2ZXJ5IG9vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29uZyBpbnB1dA=="
    };
    const char *pem_type="PEMTESTDATA";
    bool ok=true;
    for(size_t i=0; i<sizeof(raw)/sizeof(raw[0]); i++)
    {
        std::string pem=std::string("Some leading text\r\n-----BEGIN ")+pem_type+"-----\n"+encoded[i]+"\n-----END "+pem_type+"-----\n";
        const size_t chunk_sizes[]= {1,2,3,7,pem.length()};
        for(size_t j=0; j<sizeof(chunk_sizes)/sizeof(chunk_sizes[0]); j++)
        {
            hasn1_file_pem_blocks_t blocks;
            bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)pem.data(),pem.length(),HASN1_FILE_PEM_MODE_PEM,chunk_sizes[j],blocks);
            bool same=decode_ok && (blocks.size()==1) && (blocks[0].label==pem_type)
                      && (blocks[0].data.size()==strlen(raw[i]))
                      && (memcmp(blocks[0].data.data(),raw[i],strlen(raw[i]))==0);
            printf("hcrypto asn1 pem b64 test %d chunk %d: %s\r\n",(int)i,(int)chunk_sizes[j],same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
    }
    return ok;
}

static bool hasn1_file_pem_test_invalid(void)
{
    bool ok=true;
    {
        /*
         * 数据行中出现非Base64字符。
         */
        const char *invalid="-----BEGIN PEMTESTDATA-----\nYWJj\n:YWJj\n-----END PEMTESTDATA-----\n";
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)invalid,strlen(invalid),HASN1_FILE_PEM_MODE_PEM,5,blocks);
        printf("hcrypto asn1 pem invalid char test: %s\r\n",decode_ok?"failed":"ok");
        if(decode_ok)
        {
            ok=false;
        }
    }
    {
        const char *empty="-----BEGIN CERTIFICATE-----\n"
                          "-\n"
                          "-----END CERTIFICATE-----";
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)empty,strlen(empty),HASN1_FILE_PEM_MODE_PEM,3,blocks);
        printf("hcrypto asn1 pem empty payload test: %s\r\n",decode_ok?"failed":"ok");
        if(decode_ok)
        {
            ok=false;
        }
    }
    {
        /*
         * BEGIN/END标签不一致。
         */
        const char *mismatch="-----BEGIN X-----\nYWJj\n-----END Y-----\n";
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)mismatch,strlen(mismatch),HASN1_FILE_PEM_MODE_PEM,4,blocks);
        printf("hcrypto asn1 pem label mismatch test: %s\r\n",decode_ok?"failed":"ok");
        if(decode_ok)
        {
            ok=false;
        }
    }
    return ok;
}

static bool hasn1_file_pem_test_header(void)
{
    /*
     * 带PEM头的数据。
     */
    const char *protected_pem="-----BEGIN RSA PRIVATE KEY-----\n"
                              "Proc-Type: 4,ENCRYPTED\n"
                              "DEK-Info: AES-256-CBC,4A44448ED28992710556549B35100CEA\n"
                              "\n"
                              "Xw3INxKeH+rUUF57mjATpvj6zknVhedwrlRmRvnwlLv5wqIy5Ae4UVLPh7SUswfC\n"
                              "-----END RSA PRIVATE KEY-----\n";
    hasn1_file_pem_blocks_t blocks;
    bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)protected_pem,strlen(protected_pem),HASN1_FILE_PEM_MODE_PEM,1,blocks);
    bool same=decode_ok && (blocks.size()==1) && (blocks[0].label=="RSA PRIVATE KEY") && (blocks[0].data.size()==48);
    printf("hcrypto asn1 pem header test: %s\r\n",same?"ok":"failed");
    return same;
}

static bool hasn1_file_pem_test_decrypt_one(const char *name,const char *pem,const uint8_t expected_hash[32],const char *expected_label)
{
    static const uint8_t password[]="testpass";
    static const uint8_t wrong_password[]="wrongpass";
    uint8_t der[4096];
    char label[128];
    size_t der_length=0;
    bool read_ok=hasn1_file_pem_private_key_read_ex((const uint8_t *)pem,strlen(pem),password,sizeof(password)-1,der,sizeof(der),&der_length,label,sizeof(label));
    uint8_t digest[32]={0};
    bool digest_ok=read_ok && (hsha2_sha256(der,der_length,digest)==0) && (memcmp(digest,expected_hash,sizeof(digest))==0);
    bool label_ok=read_ok && (strcmp(label,expected_label)==0);
    bool parse_ok=false;
    if(digest_ok && label_ok)
    {
        hasn1_file_pem_object_t object;
        if(hasn1_file_pem_parse_object(der,der_length,label,&object,NULL,NULL))
        {
            if(strcmp(label,"PRIVATE KEY")==0)
            {
                parse_ok=(object.type==HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
                         && (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA);
            }
            else
            {
                parse_ok=(object.type==HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY);
            }
        }
    }
    size_t wrong_length=0;
    char wrong_label[128];
    bool wrong_ok=hasn1_file_pem_private_key_read_ex((const uint8_t *)pem,strlen(pem),wrong_password,sizeof(wrong_password)-1,der,sizeof(der),&wrong_length,wrong_label,sizeof(wrong_label));
    bool same=read_ok && digest_ok && label_ok && parse_ok && (!wrong_ok);
    printf("hcrypto asn1 pem decrypt %s: %s\r\n",name,same?"ok":"failed");
    return same;
}

static bool hasn1_file_pem_test_encrypted(void)
{
    bool ok=true;
    ok=(ok && hasn1_file_pem_test_decrypt_one("trad-aes256",pem_trad_aes256,trad_plain_sha256,"RSA PRIVATE KEY"));
    ok=(ok && hasn1_file_pem_test_decrypt_one("trad-aes128",pem_trad_aes128,trad_plain_sha256,"RSA PRIVATE KEY"));
    ok=(ok && hasn1_file_pem_test_decrypt_one("trad-des3",pem_trad_des3,trad_plain_sha256,"RSA PRIVATE KEY"));
    ok=(ok && hasn1_file_pem_test_decrypt_one("pkcs8-aes256",pem_pkcs8_aes256,pkcs8_plain_sha256,"PRIVATE KEY"));
    return ok;
}

static bool hasn1_file_pem_test_cert_key_cert(void)
{
    const uint8_t *data=hbox_unittest_resource_get("pem/cert-key-cert.pem");
    size_t data_length=hbox_unittest_resource_size("pem/cert-key-cert.pem");
    if((data==NULL) || (data_length==0))
    {
        printf("hcrypto asn1 pem cert-key-cert: skipped(no resource)\r\n");
        return true;
    }

    hasn1_file_pem_blocks_t blocks;
    bool decode_ok=hasn1_file_pem_test_decode(data,data_length,HASN1_FILE_PEM_MODE_PEM,7,blocks);
    bool same=decode_ok && (blocks.size()==3);
    if(same)
    {
        same=(blocks[0].label=="CERTIFICATE") && (blocks[1].label=="PRIVATE KEY") && (blocks[2].label=="CERTIFICATE");
    }
    for(size_t i=0; same && i<blocks.size(); i++)
    {
        same=(!blocks[i].data.empty()) && (blocks[i].data[0]==0x30);
        if(same)
        {
            same=hasn1_ber_parse([](void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
            {
                (void)usr;
                (void)depth;
                (void)index;
                (void)type;
                (void)value;
            },NULL,0,blocks[i].data.data(),blocks[i].data.size());
        }
    }
    if(same)
    {
        same=(blocks[0].data==blocks[2].data);
    }
    printf("hcrypto asn1 pem cert-key-cert test: %s\r\n",same?"ok":"failed");
    return same;
}

static bool hasn1_file_pem_test_roundtrip(void)
{
    bool ok=true;
    std::vector<uint8_t> data;
    for(size_t i=0; i<1024; i++)
    {
        data.push_back((uint8_t)((i*37+11)&0xFF));
    }

    {
        std::string text;
        bool encode_ok=hasn1_file_pem_test_encode(data,"TEST DATA",NULL,5,text);
        bool format_ok=encode_ok && (text.find("-----BEGIN TEST DATA-----\n")==0)
                       && (text.find("-----END TEST DATA-----\n")!=std::string::npos);
        if(format_ok)
        {
            /*
             * 检查编码行宽不超过64。
             */
            size_t pos=0;
            while(pos<text.size())
            {
                size_t end=text.find('\n',pos);
                if(end==std::string::npos)
                {
                    break;
                }
                std::string line=text.substr(pos,end-pos);
                if((line.find("-----")==std::string::npos) && (line.size()>HASN1_FILE_PEM_LINE_LENGTH))
                {
                    format_ok=false;
                    break;
                }
                pos=end+1;
            }
        }
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)text.data(),text.size(),HASN1_FILE_PEM_MODE_PEM,11,blocks);
        bool same=format_ok && decode_ok && (blocks.size()==1) && (blocks[0].data==data);
        printf("hcrypto asn1 pem encode/decode roundtrip test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        /*
         * 无装甲Base64。
         */
        std::string text;
        bool encode_ok=hasn1_file_pem_test_encode(data,NULL,NULL,3,text);
        bool format_ok=encode_ok && (text.find("-----")==std::string::npos);
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)text.data(),text.size(),HASN1_FILE_PEM_MODE_BASE64,13,blocks);
        bool same=format_ok && decode_ok && (blocks.size()==1) && (blocks[0].data==data);
        printf("hcrypto asn1 base64 encode/decode roundtrip test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    return ok;
}

static bool hasn1_file_pem_test_binary_auto(void)
{
    bool ok=true;
    std::vector<uint8_t> data;
    for(size_t i=0; i<300; i++)
    {
        data.push_back((uint8_t)(i&0xFF));
    }

    {
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode(data.data(),data.size(),HASN1_FILE_PEM_MODE_AUTO,1,blocks);
        bool same=decode_ok && (blocks.size()==1) && (blocks[0].label.empty()) && (blocks[0].data==data);
        printf("hcrypto asn1 pem auto binary test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const char *pem="  \r\n-----BEGIN PEMTESTDATA-----\naGVsbG8gd29ybGQ=\n-----END PEMTESTDATA-----\n";
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)pem,strlen(pem),HASN1_FILE_PEM_MODE_AUTO,2,blocks);
        bool same=decode_ok && (blocks.size()==1) && (blocks[0].label=="PEMTESTDATA")
                  && (blocks[0].data.size()==11) && (memcmp(blocks[0].data.data(),"hello world",11)==0);
        printf("hcrypto asn1 pem auto armored test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    return ok;
}

static bool hasn1_file_pem_test_crlf_bom(void)
{
    const uint8_t bom[]= {0xEF,0xBB,0xBF};
    std::string pem="-----BEGIN PEMTESTDATA-----\r\n";
    pem+="aGVsbG8gd29ybGQ=\r\n";
    pem+="-----END PEMTESTDATA-----\r\n";
    std::vector<uint8_t> data;
    data.insert(data.end(),bom,bom+sizeof(bom));
    data.insert(data.end(),pem.begin(),pem.end());
    hasn1_file_pem_blocks_t blocks;
    bool decode_ok=hasn1_file_pem_test_decode(data.data(),data.size(),HASN1_FILE_PEM_MODE_PEM,1,blocks);
    bool same=decode_ok && (blocks.size()==1) && (blocks[0].data.size()==11)
              && (memcmp(blocks[0].data.data(),"hello world",11)==0);
    printf("hcrypto asn1 pem crlf/bom test: %s\r\n",same?"ok":"failed");
    return same;
}

typedef struct
{
    std::vector<hasn1_file_pem_field_t> fields;
} hasn1_file_pem_field_log_t;

static bool hasn1_file_pem_test_field_callback(void *usr,hasn1_file_pem_object_type_t type,const char *label,hasn1_file_pem_field_t field,const hasn1_file_pem_slice_t *value)
{
    (void)type;
    (void)label;
    if((value==NULL) || (value->data==NULL) || (value->length==0))
    {
        return false;
    }
    hasn1_file_pem_field_log_t *log=(hasn1_file_pem_field_log_t *)usr;
    log->fields.push_back(field);
    return true;
}

static bool hasn1_file_pem_test_has_field(const hasn1_file_pem_field_log_t &log,hasn1_file_pem_field_t field)
{
    return std::find(log.fields.begin(),log.fields.end(),field)!=log.fields.end();
}

static bool hasn1_file_pem_test_load_resource(const char *name,std::string &label,std::vector<uint8_t> &der)
{
    const uint8_t *data=hbox_unittest_resource_get(name);
    size_t data_length=hbox_unittest_resource_size(name);
    if((data==NULL) || (data_length==0))
    {
        return false;
    }
    hasn1_file_pem_blocks_t blocks;
    if(!hasn1_file_pem_test_decode(data,data_length,HASN1_FILE_PEM_MODE_PEM,9,blocks) || (blocks.size()!=1))
    {
        return false;
    }
    label=blocks[0].label;
    der=blocks[0].data;
    return !der.empty();
}

static bool hasn1_file_pem_test_objects(void)
{
    bool ok=true;

    std::vector<uint8_t> rsa_private_modulus;
    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/alt1-key.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
                  && (object.data.rsa_private_key.algorithm.length>0)
                  && (object.data.rsa_private_key.private_key.length>0)
                  && (object.data.rsa_private_key.modulus.length>0)
                  && (object.data.rsa_private_key.public_exponent.length>0)
                  && (object.data.rsa_private_key.private_exponent.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_MODULUS)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_PRIVATE_EXPONENT);
        if(same)
        {
            hasn1_file_pem_slice_t value;
            same=hasn1_file_pem_slice_value(&object.data.rsa_private_key.modulus,&value);
            if(same)
            {
                rsa_private_modulus.assign(value.data,value.data+value.length);
            }
        }
        printf("hcrypto asn1 pem PKCS#8 object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/rsapublickey.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
                  && (object.data.rsa_public_key.algorithm.length>0)
                  && (object.data.rsa_public_key.public_key.length>0)
                  && (object.data.rsa_public_key.modulus.length>0)
                  && (object.data.rsa_public_key.public_exponent.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_MODULUS);
        printf("hcrypto asn1 pem SubjectPublicKeyInfo object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/rsapublickey-pkcs1.pem",label,der);
        hasn1_file_pem_object_t object;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,NULL,NULL);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_RSA_PUBLIC_KEY)
                  && (object.data.rsa_public_key.modulus.length>0)
                  && (object.data.rsa_public_key.public_exponent.length>0);
        printf("hcrypto asn1 pem RSA public key object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("emqx/client-key.pem",label,der);
        hasn1_file_pem_object_t object;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,NULL,NULL);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY)
                  && (object.data.rsa_private_key.modulus.length>0)
                  && (object.data.rsa_private_key.private_exponent.length>0);
        printf("hcrypto asn1 pem RSA private key object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/alt1-cert.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE)
                  && (object.data.certificate.tbs_certificate.length>0)
                  && (object.data.certificate.version.length>0)
                  && (object.data.certificate.serial_number.length>0)
                  && (object.data.certificate.issuer.length>0)
                  && (object.data.certificate.subject.length>0)
                  && (object.data.certificate.not_before.length>0)
                  && (object.data.certificate.not_after.length>0)
                  && (object.data.certificate.subject_public_key_info.length>0)
                  && (object.data.certificate.signature_algorithm.length>0)
                  && (object.data.certificate.signature.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_SUBJECT)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_EXTENSIONS);
        if(same && !rsa_private_modulus.empty())
        {
            hasn1_file_pem_object_t public_key_object;
            hasn1_file_pem_slice_t public_key_slice=object.data.certificate.subject_public_key_info;
            same=hasn1_file_pem_parse_object(public_key_slice.data,public_key_slice.length,"PUBLIC KEY",&public_key_object,NULL,NULL);
            if(same)
            {
                hasn1_file_pem_slice_t modulus_value;
                same=hasn1_file_pem_slice_value(&public_key_object.data.rsa_public_key.modulus,&modulus_value);
                if(same)
                {
                    same=(modulus_value.length==rsa_private_modulus.size())
                         && (memcmp(modulus_value.data,rsa_private_modulus.data(),modulus_value.length)==0);
                }
            }
        }
        printf("hcrypto asn1 pem certificate object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/req.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE_REQUEST)
                  && (object.data.certificate_request.certification_request_info.length>0)
                  && (object.data.certificate_request.version.length>0)
                  && (object.data.certificate_request.subject.length>0)
                  && (object.data.certificate_request.subject_public_key_info.length>0)
                  && (object.data.certificate_request.signature_algorithm.length>0)
                  && (object.data.certificate_request.signature.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_SUBJECT)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_ATTRIBUTES);
        printf("hcrypto asn1 pem certificate request object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/dsa-private.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_DSA_PRIVATE_KEY)
                  && (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
                  && (object.data.dsa_private_key.version.length>0)
                  && (object.data.dsa_private_key.p.length>0)
                  && (object.data.dsa_private_key.q.length>0)
                  && (object.data.dsa_private_key.g.length>0)
                  && (object.data.dsa_private_key.public_key.length>0)
                  && (object.data.dsa_private_key.private_key.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_P)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_G);
        printf("hcrypto asn1 pem DSA private key object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/ec-private.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY)
                  && (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
                  && (object.data.ec_private_key.version.length>0)
                  && (object.data.ec_private_key.private_key.length>0)
                  && (object.data.ec_private_key.parameters.length>0)
                  && (object.data.ec_private_key.public_key.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_PARAMETERS);
        printf("hcrypto asn1 pem EC private key object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const char *names[]= {"pem/ed25519-private.pem","pem/ed448-private.pem","pem/x25519-private.pem"};
        const hasn1_file_pem_pkey_algorithm_t algorithms[]=
        {
            HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519,
            HASN1_FILE_PEM_PKEY_ALGORITHM_ED448,
            HASN1_FILE_PEM_PKEY_ALGORITHM_X25519
        };
        for(size_t i=0; i<sizeof(names)/sizeof(names[0]); i++)
        {
            std::string label;
            std::vector<uint8_t> der;
            bool loaded=hasn1_file_pem_test_load_resource(names[i],label,der);
            hasn1_file_pem_object_t object;
            bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,NULL,NULL);
            bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
                      && (object.data.pkey.algorithm_type==algorithms[i])
                      && (object.data.pkey.algorithm.length>0)
                      && (object.data.pkey.private_key.length>0);
            printf("hcrypto asn1 pem private key object test %d: %s\r\n",(int)i,same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
    }

    {
        const char *names[]= {"pem/ed25519-public.pem","pem/ec-public.pem","pem/dsa-public.pem","pem/sm2-public.pem","pem/x25519-public.pem","pem/ed448-public.pem","pem/x448-public.pem"};
        const hasn1_file_pem_pkey_algorithm_t algorithms[]=
        {
            HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519,
            HASN1_FILE_PEM_PKEY_ALGORITHM_EC,
            HASN1_FILE_PEM_PKEY_ALGORITHM_DSA,
            HASN1_FILE_PEM_PKEY_ALGORITHM_SM2,
            HASN1_FILE_PEM_PKEY_ALGORITHM_X25519,
            HASN1_FILE_PEM_PKEY_ALGORITHM_ED448,
            HASN1_FILE_PEM_PKEY_ALGORITHM_X448
        };
        for(size_t i=0; i<sizeof(names)/sizeof(names[0]); i++)
        {
            std::string label;
            std::vector<uint8_t> der;
            bool loaded=hasn1_file_pem_test_load_resource(names[i],label,der);
            hasn1_file_pem_object_t object;
            bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,NULL,NULL);
            bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
                      && (object.data.pkey.algorithm_type==algorithms[i])
                      && (object.data.pkey.algorithm.length>0)
                      && (object.data.pkey.public_key.length>0);
            printf("hcrypto asn1 pem public key object test %d: %s\r\n",(int)i,same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
    }

    return ok;
}

static bool hasn1_file_pem_test_crypto_api(void)
{
    bool ok=true;

    {
        const uint8_t *pem=hbox_unittest_resource_get("pem/rsapublickey.pem");
        size_t pem_length=hbox_unittest_resource_size("pem/rsapublickey.pem");
        hrsa2048_public_key_t public_key;
        memset(&public_key,0,sizeof(public_key));
        bool read_ok=(pem!=NULL) && hasn1_file_pem_hrsa2048_public_key_read(pem,pem_length,&public_key);
        std::string text;
        bool write_ok=read_ok && hasn1_file_pem_hrsa2048_public_key_write(hasn1_file_pem_test_text_callback,&text,&public_key);
        hrsa2048_public_key_t public_key2;
        memset(&public_key2,0,sizeof(public_key2));
        bool read_back=write_ok && hasn1_file_pem_hrsa2048_public_key_read((const uint8_t *)text.data(),text.size(),&public_key2);
        bool same=read_back && (memcmp(&public_key,&public_key2,sizeof(public_key))==0);
        printf("hcrypto asn1 pem RSA2048 public key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *public_pem=hbox_unittest_resource_get("pem/rsa1024-public.pem");
        size_t public_pem_length=hbox_unittest_resource_size("pem/rsa1024-public.pem");
        hrsa1024_public_key_t public_key;
        memset(&public_key,0,sizeof(public_key));
        bool public_read=hasn1_file_pem_hrsa1024_public_key_read(public_pem,public_pem_length,&public_key);
        std::string public_text;
        bool public_write=public_read && hasn1_file_pem_hrsa1024_public_key_write(hasn1_file_pem_test_text_callback,&public_text,&public_key);
        hrsa1024_public_key_t public_key2;
        memset(&public_key2,0,sizeof(public_key2));
        bool public_read_back=public_write && hasn1_file_pem_hrsa1024_public_key_read((const uint8_t *)public_text.data(),public_text.size(),&public_key2);

        const uint8_t *private_pem=hbox_unittest_resource_get("pem/rsa1024-private.pem");
        size_t private_pem_length=hbox_unittest_resource_size("pem/rsa1024-private.pem");
        hrsa1024_private_key_t private_key;
        memset(&private_key,0,sizeof(private_key));
        bool private_read=hasn1_file_pem_hrsa1024_private_key_read(private_pem,private_pem_length,&private_key);
        std::string private_text;
        bool private_write=private_read && hasn1_file_pem_hrsa1024_private_key_write(hasn1_file_pem_test_text_callback,&private_text,&private_key,&public_key);
        hrsa1024_private_key_t private_key2;
        memset(&private_key2,0,sizeof(private_key2));
        bool private_read_back=private_write && hasn1_file_pem_hrsa1024_private_key_read((const uint8_t *)private_text.data(),private_text.size(),&private_key2);

        bool same=public_read_back && private_read_back
                  && (memcmp(&public_key,&public_key2,sizeof(public_key))==0)
                  && (memcmp(&private_key,&private_key2,sizeof(private_key))==0);
        printf("hcrypto asn1 pem RSA1024 key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *pem=hbox_unittest_resource_get("pem/alt1-key.pem");
        size_t pem_length=hbox_unittest_resource_size("pem/alt1-key.pem");
        hrsa2048_private_key_t private_key;
        memset(&private_key,0,sizeof(private_key));
        bool read_ok=(pem!=NULL) && hasn1_file_pem_hrsa2048_private_key_read(pem,pem_length,&private_key);
        std::string text;
        bool write_ok=read_ok && hasn1_file_pem_hrsa2048_private_key_write(hasn1_file_pem_test_text_callback,&text,&private_key,NULL);
        hrsa2048_private_key_t private_key2;
        memset(&private_key2,0,sizeof(private_key2));
        bool read_back=write_ok && hasn1_file_pem_hrsa2048_private_key_read((const uint8_t *)text.data(),text.size(),&private_key2);
        bool same=read_back && (memcmp(&private_key,&private_key2,sizeof(private_key))==0);
        printf("hcrypto asn1 pem RSA2048 private key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *cert_pem=hbox_unittest_resource_get("emqx/client-cert.pem");
        size_t cert_pem_length=hbox_unittest_resource_size("emqx/client-cert.pem");
        hrsa2048_public_key_t public_key;
        memset(&public_key,0,sizeof(public_key));
        bool cert_ok=(cert_pem!=NULL) && hasn1_file_pem_hrsa2048_public_key_read(cert_pem,cert_pem_length,&public_key);

        const uint8_t *key_pem=hbox_unittest_resource_get("emqx/client-key.pem");
        size_t key_pem_length=hbox_unittest_resource_size("emqx/client-key.pem");
        hrsa2048_private_key_t private_key;
        memset(&private_key,0,sizeof(private_key));
        bool key_ok=(key_pem!=NULL) && hasn1_file_pem_hrsa2048_private_key_read(key_pem,key_pem_length,&private_key);
        bool same=cert_ok && key_ok && (memcmp(&public_key.n,&private_key.n,sizeof(public_key.n))==0);
        printf("hcrypto asn1 pem RSA certificate public key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *private_pem=hbox_unittest_resource_get("pem/ec-private.pem");
        size_t private_pem_length=hbox_unittest_resource_size("pem/ec-private.pem");
        hecdsa256_private_key_t private_key;
        memset(private_key,0,sizeof(private_key));
        bool private_ok=(private_pem!=NULL) && hasn1_file_pem_hecdsa256_private_key_read(private_pem,private_pem_length,private_key);

        const uint8_t *public_pem=hbox_unittest_resource_get("pem/ec-public.pem");
        size_t public_pem_length=hbox_unittest_resource_size("pem/ec-public.pem");
        hecdsa256_public_key_t public_key;
        memset(public_key,0,sizeof(public_key));
        bool public_ok=(public_pem!=NULL) && hasn1_file_pem_hecdsa256_public_key_read(public_pem,public_pem_length,public_key);

        std::string private_text;
        std::string public_text;
        bool private_write=private_ok && hasn1_file_pem_hecdsa256_private_key_write(hasn1_file_pem_test_text_callback,&private_text,private_key);
        bool public_write=public_ok && hasn1_file_pem_hecdsa256_public_key_write(hasn1_file_pem_test_text_callback,&public_text,public_key);

        hecdsa256_private_key_t private_key2;
        hecdsa256_public_key_t public_key2;
        memset(private_key2,0,sizeof(private_key2));
        memset(public_key2,0,sizeof(public_key2));
        bool private_read_back=private_write && hasn1_file_pem_hecdsa256_private_key_read((const uint8_t *)private_text.data(),private_text.size(),private_key2);
        bool public_read_back=public_write && hasn1_file_pem_hecdsa256_public_key_read((const uint8_t *)public_text.data(),public_text.size(),public_key2);
        bool same=private_read_back && public_read_back
                  && (memcmp(private_key,private_key2,sizeof(private_key))==0)
                  && (memcmp(public_key,public_key2,sizeof(public_key))==0);
        printf("hcrypto asn1 pem ECDSA256 key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *private_pem=hbox_unittest_resource_get("pem/sm2-legacy-private.pem");
        size_t private_pem_length=hbox_unittest_resource_size("pem/sm2-legacy-private.pem");
        hsm2_private_key_t private_key;
        memset(private_key,0,sizeof(private_key));
        bool private_read=(private_pem!=NULL) && hasn1_file_pem_hsm2_private_key_read(private_pem,private_pem_length,private_key);

        hsm2_public_key_t public_key;
        memset(public_key,0,sizeof(public_key));
        bool public_from_private=private_read && hsm2_public_key_from_private(&hsm2_curve_sm2,public_key,private_key);

        std::string public_text;
        bool public_write=public_from_private && hasn1_file_pem_hsm2_public_key_write(hasn1_file_pem_test_text_callback,&public_text,public_key);
        hsm2_public_key_t public_key2;
        memset(public_key2,0,sizeof(public_key2));
        bool public_read_back=public_write && hasn1_file_pem_hsm2_public_key_read((const uint8_t *)public_text.data(),public_text.size(),public_key2);

        std::string private_text;
        bool private_write=private_read && hasn1_file_pem_hsm2_private_key_write(hasn1_file_pem_test_text_callback,&private_text,private_key);
        hsm2_private_key_t private_key2;
        memset(private_key2,0,sizeof(private_key2));
        bool private_read_back=private_write && hasn1_file_pem_hsm2_private_key_read((const uint8_t *)private_text.data(),private_text.size(),private_key2);

        bool same=public_read_back && private_read_back
                  && (memcmp(public_key,public_key2,sizeof(public_key))==0)
                  && (memcmp(private_key,private_key2,sizeof(private_key))==0);
        printf("hcrypto asn1 pem SM2 key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *private_pem=hbox_unittest_resource_get("pem/sm2-pkcs8-private.pem");
        size_t private_pem_length=hbox_unittest_resource_size("pem/sm2-pkcs8-private.pem");
        hsm2_private_key_t private_key;
        memset(private_key,0,sizeof(private_key));
        bool private_read=(private_pem!=NULL) && hasn1_file_pem_hsm2_private_key_read(private_pem,private_pem_length,private_key);

        const uint8_t *public_pem=hbox_unittest_resource_get("pem/sm2-public.pem");
        size_t public_pem_length=hbox_unittest_resource_size("pem/sm2-public.pem");
        hsm2_public_key_t public_key;
        memset(public_key,0,sizeof(public_key));
        bool public_read=(public_pem!=NULL) && hasn1_file_pem_hsm2_public_key_read(public_pem,public_pem_length,public_key);

        hsm2_public_key_t derived_public_key;
        memset(derived_public_key,0,sizeof(derived_public_key));
        bool derived=private_read && hsm2_public_key_from_private(&hsm2_curve_sm2,derived_public_key,private_key);
        bool same=public_read && derived && (memcmp(public_key,derived_public_key,sizeof(public_key))==0);
        printf("hcrypto asn1 pem SM2 PKCS#8 private/public key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *cert_pem=hbox_unittest_resource_get("pem/sm2-cert.pem");
        size_t cert_pem_length=hbox_unittest_resource_size("pem/sm2-cert.pem");
        hsm2_public_key_t cert_public_key;
        memset(cert_public_key,0,sizeof(cert_public_key));
        bool cert_read=(cert_pem!=NULL) && hasn1_file_pem_hsm2_public_key_read(cert_pem,cert_pem_length,cert_public_key);

        const uint8_t *public_pem=hbox_unittest_resource_get("pem/sm2-public.pem");
        size_t public_pem_length=hbox_unittest_resource_size("pem/sm2-public.pem");
        hsm2_public_key_t public_key;
        memset(public_key,0,sizeof(public_key));
        bool public_read=(public_pem!=NULL) && hasn1_file_pem_hsm2_public_key_read(public_pem,public_pem_length,public_key);
        bool same=cert_read && public_read && (memcmp(cert_public_key,public_key,sizeof(public_key))==0);
        printf("hcrypto asn1 pem SM2 certificate public key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

#define HASN1_FILE_PEM_TEST_ECDSA_PEM(bits,private_name,public_name,curve) \
    do \
    { \
        const uint8_t *private_pem=hbox_unittest_resource_get(private_name); \
        size_t private_pem_length=hbox_unittest_resource_size(private_name); \
        const uint8_t *public_pem=hbox_unittest_resource_get(public_name); \
        size_t public_pem_length=hbox_unittest_resource_size(public_name); \
        hecdsa##bits##_private_key_t private_key; \
        hecdsa##bits##_public_key_t public_key; \
        hecdsa##bits##_public_key_t derived_public_key; \
        memset(private_key,0,sizeof(private_key)); \
        memset(public_key,0,sizeof(public_key)); \
        memset(derived_public_key,0,sizeof(derived_public_key)); \
        bool private_ok=(private_pem!=NULL) && hasn1_file_pem_hecdsa##bits##_private_key_read(private_pem,private_pem_length,private_key); \
        bool public_ok=(public_pem!=NULL) && hasn1_file_pem_hecdsa##bits##_public_key_read(public_pem,public_pem_length,public_key); \
        bool derived_ok=private_ok && hecdsa##bits##_public_key_from_private(curve,derived_public_key,private_key); \
        bool public_same=public_ok && derived_ok && (memcmp(public_key,derived_public_key,sizeof(public_key))==0); \
        std::string private_text; \
        std::string public_text; \
        bool private_write=private_ok && hasn1_file_pem_hecdsa##bits##_private_key_write(hasn1_file_pem_test_text_callback,&private_text,private_key); \
        bool public_write=public_ok && hasn1_file_pem_hecdsa##bits##_public_key_write(hasn1_file_pem_test_text_callback,&public_text,public_key); \
        hecdsa##bits##_private_key_t private_key2; \
        hecdsa##bits##_public_key_t public_key2; \
        memset(private_key2,0,sizeof(private_key2)); \
        memset(public_key2,0,sizeof(public_key2)); \
        bool private_read_back=private_write && hasn1_file_pem_hecdsa##bits##_private_key_read((const uint8_t *)private_text.data(),private_text.size(),private_key2); \
        bool public_read_back=public_write && hasn1_file_pem_hecdsa##bits##_public_key_read((const uint8_t *)public_text.data(),public_text.size(),public_key2); \
        bool same=public_same && private_read_back && public_read_back \
                  && (memcmp(private_key,private_key2,sizeof(private_key))==0) \
                  && (memcmp(public_key,public_key2,sizeof(public_key))==0); \
        printf("hcrypto asn1 pem ECDSA%d key API test: %s\r\n",(int)bits,same?"ok":"failed"); \
        if(!same) \
        { \
            ok=false; \
        } \
    } while(0)

    HASN1_FILE_PEM_TEST_ECDSA_PEM(224,"pem/ec-p224-private.pem","pem/ec-p224-public.pem",&hecdsa224_curve_secp224r1);
    HASN1_FILE_PEM_TEST_ECDSA_PEM(384,"pem/ec-p384-private.pem","pem/ec-p384-public.pem",&hecdsa384_curve_secp384r1);
    HASN1_FILE_PEM_TEST_ECDSA_PEM(521,"pem/ec-p521-private.pem","pem/ec-p521-public.pem",&hecdsa521_curve_secp521r1);
#undef HASN1_FILE_PEM_TEST_ECDSA_PEM

    {
        uint8_t user_key[HSM4_BLOCK_SIZE]= {0x01,0x23,0x45,0x67,0x89,0xAB,0xCD,0xEF,0xFE,0xDC,0xBA,0x98,0x76,0x54,0x32,0x10};
        hsm4_key_t encrypt_key;
        hsm4_key_t decrypt_key;
        memset(&encrypt_key,0,sizeof(encrypt_key));
        memset(&decrypt_key,0,sizeof(decrypt_key));
        hsm4_set_encrypt_key(user_key,&encrypt_key);
        std::string text;
        bool write_ok=hasn1_file_pem_hsm4_key_write(hasn1_file_pem_test_text_callback,&text,&encrypt_key);
        hsm4_key_t encrypt_key2;
        hsm4_key_t decrypt_key2;
        memset(&encrypt_key2,0,sizeof(encrypt_key2));
        memset(&decrypt_key2,0,sizeof(decrypt_key2));
        bool read_ok=write_ok && hasn1_file_pem_hsm4_key_read((const uint8_t *)text.data(),text.size(),&encrypt_key2,&decrypt_key2);
        uint8_t plain[HSM4_BLOCK_SIZE]= {0};
        uint8_t cipher[HSM4_BLOCK_SIZE]= {0};
        uint8_t output[HSM4_BLOCK_SIZE]= {0};
        for(size_t i=0; i<sizeof(plain); i++)
        {
            plain[i]=(uint8_t)(i*7+3);
        }
        bool crypto_ok=read_ok;
        if(crypto_ok)
        {
            hsm4_encrypt(plain,cipher,&encrypt_key);
            hsm4_decrypt(cipher,output,&decrypt_key2);
            crypto_ok=(memcmp(plain,output,sizeof(plain))==0);
        }
        printf("hcrypto asn1 pem SM4 key API test: %s\r\n",crypto_ok?"ok":"failed");
        if(!crypto_ok)
        {
            ok=false;
        }
    }

    {
        static const uint8_t valid_spki[]=
        {
            0x30,0x1A,0x30,0x0D,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01,0x05,0x00,
            0x03,0x09,0x00,0x30,0x06,0x02,0x01,0x7F,0x02,0x01,0x03
        };
        static const uint8_t negative_spki[]=
        {
            0x30,0x1A,0x30,0x0D,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01,0x05,0x00,
            0x03,0x09,0x00,0x30,0x06,0x02,0x01,0x80,0x02,0x01,0x03
        };
        static const uint8_t nonminimal_spki[]=
        {
            0x30,0x1B,0x30,0x0D,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01,0x05,0x00,
            0x03,0x0A,0x00,0x30,0x07,0x02,0x02,0x00,0x7F,0x02,0x01,0x03
        };
        hasn1_file_pem_object_t object;
        bool strict_ok=hasn1_file_pem_parse_object(valid_spki,sizeof(valid_spki),"PUBLIC KEY",&object,NULL,NULL)
                      && !hasn1_file_pem_parse_object(negative_spki,sizeof(negative_spki),"PUBLIC KEY",&object,NULL,NULL)
                      && !hasn1_file_pem_parse_object(nonminimal_spki,sizeof(nonminimal_spki),"PUBLIC KEY",&object,NULL,NULL);
        printf("hcrypto asn1 pem RSA integer strict: %s\r\n",strict_ok?"ok":"failed");
        if(!strict_ok)
        {
            ok=false;
        }
    }

    return ok;
}

typedef struct
{
    std::string *text;
    size_t fail_index;
    size_t calls;
    bool failed;
} hasn1_file_pem_test_fail_context_t;

static bool hasn1_file_pem_test_fail_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    (void)event;
    (void)label;
    hasn1_file_pem_test_fail_context_t *context=(hasn1_file_pem_test_fail_context_t *)usr;
    size_t call=context->calls++;
    if((context->fail_index!=SIZE_MAX) && (call==context->fail_index))
    {
        context->failed=true;
        return false;
    }
    if(data!=NULL)
    {
        context->text->append((const char *)data,length);
    }
    return true;
}

static bool hasn1_file_pem_test_private_write_failure(void)
{
    bool ok=true;
    auto check_write=[&](const char *name,auto &&write_call)->bool
    {
        std::string baseline;
        bool baseline_ok=write_call(hasn1_file_pem_test_text_callback,&baseline);
        bool same=baseline_ok && !baseline.empty();
        for(size_t fail_index=0; fail_index<3 && same; fail_index++)
        {
            std::string partial;
            hasn1_file_pem_test_fail_context_t context={&partial,fail_index,0,false};
            bool result=write_call(hasn1_file_pem_test_fail_callback,&context);
            if(context.failed)
            {
                same=same && !result;
            }
            else
            {
                same=same && result && (partial==baseline);
            }
        }
        std::string again;
        bool again_ok=write_call(hasn1_file_pem_test_text_callback,&again);
        same=same && again_ok && (again==baseline);
        printf("hcrypto asn1 pem private write callback %s: %s\r\n",name,same?"ok":"failed");
        return same;
    };

    {
        const uint8_t *pem=hbox_unittest_resource_get("pem/rsa1024-private.pem");
        size_t pem_length=hbox_unittest_resource_size("pem/rsa1024-private.pem");
        hrsa1024_private_key_t key;
        memset(&key,0,sizeof(key));
        if((pem==NULL) || (pem_length==0) || !hasn1_file_pem_hrsa1024_private_key_read(pem,pem_length,&key))
        {
            printf("hcrypto asn1 pem private write callback rsa1024: skipped(no resource)\r\n");
        }
        else
        {
            ok=check_write("rsa1024",[&](hasn1_file_pem_callback_t callback,void *usr)
            {
                return hasn1_file_pem_hrsa1024_private_key_write(callback,usr,&key,NULL);
            }) && ok;
        }
    }
    {
        const uint8_t *pem=hbox_unittest_resource_get("pem/ec-private.pem");
        size_t pem_length=hbox_unittest_resource_size("pem/ec-private.pem");
        hecdsa256_private_key_t key;
        memset(key,0,sizeof(key));
        if((pem==NULL) || (pem_length==0) || !hasn1_file_pem_hecdsa256_private_key_read(pem,pem_length,key))
        {
            printf("hcrypto asn1 pem private write callback ec256: skipped(no resource)\r\n");
        }
        else
        {
            ok=check_write("ec256",[&](hasn1_file_pem_callback_t callback,void *usr)
            {
                return hasn1_file_pem_hecdsa256_private_key_write(callback,usr,key);
            }) && ok;
        }
    }
    {
        const uint8_t *pem=hbox_unittest_resource_get("pem/ec-p224-private.pem");
        size_t pem_length=hbox_unittest_resource_size("pem/ec-p224-private.pem");
        hecdsa224_private_key_t key;
        memset(key,0,sizeof(key));
        if((pem==NULL) || (pem_length==0) || !hasn1_file_pem_hecdsa224_private_key_read(pem,pem_length,key))
        {
            printf("hcrypto asn1 pem private write callback ec224: skipped(no resource)\r\n");
        }
        else
        {
            ok=check_write("ec224",[&](hasn1_file_pem_callback_t callback,void *usr)
            {
                return hasn1_file_pem_hecdsa224_private_key_write(callback,usr,key);
            }) && ok;
        }
    }
    {
        const uint8_t *pem=hbox_unittest_resource_get("pem/sm2-legacy-private.pem");
        size_t pem_length=hbox_unittest_resource_size("pem/sm2-legacy-private.pem");
        hsm2_private_key_t key;
        memset(key,0,sizeof(key));
        if((pem==NULL) || (pem_length==0) || !hasn1_file_pem_hsm2_private_key_read(pem,pem_length,key))
        {
            printf("hcrypto asn1 pem private write callback sm2: skipped(no resource)\r\n");
        }
        else
        {
            ok=check_write("sm2",[&](hasn1_file_pem_callback_t callback,void *usr)
            {
                return hasn1_file_pem_hsm2_private_key_write(callback,usr,key);
            }) && ok;
        }
    }
    return ok;
}

int hasn1_file_pem_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hasn1_file_pem_test_b64());
    ok=(ok && hasn1_file_pem_test_invalid());
    ok=(ok && hasn1_file_pem_test_header());
    ok=(ok && hasn1_file_pem_test_encrypted());
    ok=(ok && hasn1_file_pem_test_cert_key_cert());
    ok=(ok && hasn1_file_pem_test_roundtrip());
    ok=(ok && hasn1_file_pem_test_binary_auto());
    ok=(ok && hasn1_file_pem_test_crlf_bom());
    ok=(ok && hasn1_file_pem_test_objects());
    ok=(ok && hasn1_file_pem_test_crypto_api());
    ok=(ok && hasn1_file_pem_test_private_write_failure());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hasn1_file_pem_test(argc,argv);
}
