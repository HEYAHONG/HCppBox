/***************************************************************
 * Name:      hargon2.c
 * Purpose:   实现Argon2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hargon2.h"
#include "hblake2.h"
#include "hsecurezero.h"
#include "../hdefaults.h"
#include "string.h"

#define HARGON2_BLOCK_WORDS 128
#define HARGON2_BLOCK_SIZE 1024
#define HARGON2_SYNC_POINTS 4
#define HARGON2_ADDRESSES_IN_BLOCK 128
#define HARGON2_VERSION 0x13

typedef struct
{
    uint64_t v[HARGON2_BLOCK_WORDS];
} hargon2_block_t;

typedef struct
{
    hargon2_type_t type;
    uint32_t lanes;
    uint32_t memory_blocks;
    uint32_t passes;
    uint32_t segment_length;
    uint32_t lane_length;
} hargon2_params_t;

static uint64_t hargon2_load64(const uint8_t *input)
{
    return ((uint64_t)input[0])
           |((uint64_t)input[1]<<8)
           |((uint64_t)input[2]<<16)
           |((uint64_t)input[3]<<24)
           |((uint64_t)input[4]<<32)
           |((uint64_t)input[5]<<40)
           |((uint64_t)input[6]<<48)
           |((uint64_t)input[7]<<56);
}

static void hargon2_store32(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)value;
    output[1]=(uint8_t)(value>>8);
    output[2]=(uint8_t)(value>>16);
    output[3]=(uint8_t)(value>>24);
}

static void hargon2_store64(uint8_t *output,uint64_t value)
{
    output[0]=(uint8_t)value;
    output[1]=(uint8_t)(value>>8);
    output[2]=(uint8_t)(value>>16);
    output[3]=(uint8_t)(value>>24);
    output[4]=(uint8_t)(value>>32);
    output[5]=(uint8_t)(value>>40);
    output[6]=(uint8_t)(value>>48);
    output[7]=(uint8_t)(value>>56);
}

static uint64_t hargon2_rotr64(uint64_t value,uint32_t shift)
{
    return (value>>shift)|(value<<(64-shift));
}

static uint64_t hargon2_mul_lower(uint64_t x,uint64_t y)
{
    const uint64_t mask=0xFFFFFFFFull;
    return (x&mask)*(y&mask);
}

#define HARGON2_G(a,b,c,d)                              \
    do                                                  \
    {                                                   \
        a=a+b+2*hargon2_mul_lower(a,b);                 \
        d=hargon2_rotr64(d^a,32);                       \
        c=c+d+2*hargon2_mul_lower(c,d);                 \
        b=hargon2_rotr64(b^c,24);                       \
        a=a+b+2*hargon2_mul_lower(a,b);                 \
        d=hargon2_rotr64(d^a,16);                       \
        c=c+d+2*hargon2_mul_lower(c,d);                 \
        b=hargon2_rotr64(b^c,63);                       \
    } while(0)

static void hargon2_permute_block(hargon2_block_t *block)
{
    uint64_t *v=block->v;
    for(size_t i=0; i<8; i++)
    {
        uint64_t *b=&v[16*i];
        HARGON2_G(b[0],b[4],b[8],b[12]);
        HARGON2_G(b[1],b[5],b[9],b[13]);
        HARGON2_G(b[2],b[6],b[10],b[14]);
        HARGON2_G(b[3],b[7],b[11],b[15]);
        HARGON2_G(b[0],b[5],b[10],b[15]);
        HARGON2_G(b[1],b[6],b[11],b[12]);
        HARGON2_G(b[2],b[7],b[8],b[13]);
        HARGON2_G(b[3],b[4],b[9],b[14]);
    }
    for(size_t i=0; i<8; i++)
    {
        uint64_t *b=&v[2*i];
        HARGON2_G(b[0],b[32],b[64],b[96]);
        HARGON2_G(b[1],b[33],b[65],b[97]);
        HARGON2_G(b[16],b[48],b[80],b[112]);
        HARGON2_G(b[17],b[49],b[81],b[113]);
        HARGON2_G(b[0],b[33],b[80],b[113]);
        HARGON2_G(b[1],b[48],b[81],b[96]);
        HARGON2_G(b[16],b[49],b[64],b[97]);
        HARGON2_G(b[17],b[32],b[65],b[112]);
    }
}

static void hargon2_fill_block(const hargon2_block_t *prev,const hargon2_block_t *ref,hargon2_block_t *next,bool with_xor)
{
    hargon2_block_t block_r;
    hargon2_block_t tmp;
    memcpy(&block_r,ref,sizeof(block_r));
    for(size_t i=0; i<HARGON2_BLOCK_WORDS; i++)
    {
        block_r.v[i]^=prev->v[i];
    }
    memcpy(&tmp,&block_r,sizeof(tmp));
    if(with_xor)
    {
        for(size_t i=0; i<HARGON2_BLOCK_WORDS; i++)
        {
            tmp.v[i]^=next->v[i];
        }
    }
    hargon2_permute_block(&block_r);
    for(size_t i=0; i<HARGON2_BLOCK_WORDS; i++)
    {
        next->v[i]=tmp.v[i]^block_r.v[i];
    }
    hsecure_zero(&block_r,sizeof(block_r));
    hsecure_zero(&tmp,sizeof(tmp));
}

static void hargon2_next_addresses(hargon2_block_t *address_block,hargon2_block_t *input_block,const hargon2_block_t *zero_block)
{
    input_block->v[6]++;
    hargon2_fill_block(zero_block,input_block,address_block,false);
    hargon2_fill_block(zero_block,address_block,address_block,false);
}

static bool hargon2_data_independent(hargon2_type_t type,uint32_t pass,uint8_t slice)
{
    switch(type)
    {
    case HARGON2_TYPE_I:
        return true;
    case HARGON2_TYPE_ID:
        return (pass==0)&&(slice<HARGON2_SYNC_POINTS/2);
    case HARGON2_TYPE_D:
    default:
        return false;
    }
}

static uint32_t hargon2_index_alpha(const hargon2_params_t *params,uint32_t pass,uint8_t slice,uint32_t index,uint32_t pseudo_rand,bool same_lane)
{
    uint32_t reference_area_size=0;
    uint32_t start_position=0;
    if(pass==0)
    {
        if(slice==0)
        {
            reference_area_size=index-1;
        }
        else if(same_lane)
        {
            reference_area_size=slice*params->segment_length+index-1;
        }
        else
        {
            reference_area_size=slice*params->segment_length+((index==0)?(uint32_t)-1:0);
        }
    }
    else
    {
        if(same_lane)
        {
            reference_area_size=params->lane_length-params->segment_length+index-1;
        }
        else
        {
            reference_area_size=params->lane_length-params->segment_length+((index==0)?(uint32_t)-1:0);
        }
        if(slice!=HARGON2_SYNC_POINTS-1)
        {
            start_position=(slice+1)*params->segment_length;
        }
    }

    uint64_t relative_position=pseudo_rand;
    relative_position=relative_position*relative_position>>32;
    relative_position=reference_area_size-1-(reference_area_size*relative_position>>32);
    uint32_t absolute_position=(uint32_t)((start_position+relative_position)%params->lane_length);
    return absolute_position;
}

static void hargon2_fill_segment(const hargon2_params_t *params,hargon2_block_t *memory,uint32_t pass,uint32_t lane,uint8_t slice)
{
    hargon2_block_t address_block;
    hargon2_block_t input_block;
    hargon2_block_t zero_block;
    bool data_independent=hargon2_data_independent(params->type,pass,slice);
    uint32_t start_index=0;

    if(data_independent)
    {
        memset(&zero_block,0,sizeof(zero_block));
        memset(&input_block,0,sizeof(input_block));
        input_block.v[0]=pass;
        input_block.v[1]=lane;
        input_block.v[2]=slice;
        input_block.v[3]=params->memory_blocks;
        input_block.v[4]=params->passes;
        input_block.v[5]=(uint32_t)params->type;
    }
    if((pass==0)&&(slice==0))
    {
        start_index=2;
        if(data_independent)
        {
            hargon2_next_addresses(&address_block,&input_block,&zero_block);
        }
    }

    uint32_t current_offset=lane*params->lane_length+slice*params->segment_length+start_index;
    uint32_t previous_offset=0;
    if((current_offset%params->lane_length)==0)
    {
        previous_offset=current_offset+params->lane_length-1;
    }
    else
    {
        previous_offset=current_offset-1;
    }

    for(uint32_t index=start_index; index<params->segment_length; index++,current_offset++,previous_offset++)
    {
        if((current_offset%params->lane_length)==1)
        {
            previous_offset=current_offset-1;
        }
        uint64_t pseudo_rand=0;
        if(data_independent)
        {
            if((index%HARGON2_ADDRESSES_IN_BLOCK)==0)
            {
                hargon2_next_addresses(&address_block,&input_block,&zero_block);
            }
            pseudo_rand=address_block.v[index%HARGON2_ADDRESSES_IN_BLOCK];
        }
        else
        {
            pseudo_rand=memory[previous_offset].v[0];
        }

        uint32_t reference_lane=(uint32_t)((pseudo_rand>>32)%params->lanes);
        if((pass==0)&&(slice==0))
        {
            reference_lane=lane;
        }
        uint32_t reference_index=hargon2_index_alpha(params,pass,slice,index,(uint32_t)(pseudo_rand&0xFFFFFFFFu),reference_lane==lane);
        hargon2_block_t *reference_block=&memory[(size_t)params->lane_length*reference_lane+reference_index];
        hargon2_block_t *current_block=&memory[current_offset];
        hargon2_fill_block(&memory[previous_offset],reference_block,current_block,(pass!=0));
    }

    if(data_independent)
    {
        hsecure_zero(&address_block,sizeof(address_block));
        hsecure_zero(&input_block,sizeof(input_block));
        hsecure_zero(&zero_block,sizeof(zero_block));
    }
}

static int hargon2_blake2b_long(uint8_t *output,size_t output_length,const uint8_t *input,size_t input_length)
{
    uint8_t output_length_bytes[4];
    hargon2_store32(output_length_bytes,(uint32_t)output_length);
    if(output_length<=HBLAKE2B_MAX_OUTPUT_SIZE)
    {
        hblake2b_context_t ctx;
        int ret=hblake2b_starts(&ctx,output_length);
        if(ret==0)
        {
            ret=hblake2b_update(&ctx,output_length_bytes,sizeof(output_length_bytes));
        }
        if(ret==0)
        {
            ret=hblake2b_update(&ctx,input,input_length);
        }
        if(ret==0)
        {
            ret=hblake2b_finish(&ctx,output,output_length);
        }
        hsecure_zero(&ctx,sizeof(ctx));
        return ret;
    }

    uint8_t buffer[HBLAKE2B_MAX_OUTPUT_SIZE];
    uint8_t input_buffer[HBLAKE2B_MAX_OUTPUT_SIZE];
    hblake2b_context_t ctx;
    int ret=hblake2b_starts(&ctx,HBLAKE2B_MAX_OUTPUT_SIZE);
    if(ret==0)
    {
        ret=hblake2b_update(&ctx,output_length_bytes,sizeof(output_length_bytes));
    }
    if(ret==0)
    {
        ret=hblake2b_update(&ctx,input,input_length);
    }
    if(ret==0)
    {
        ret=hblake2b_finish(&ctx,buffer,HBLAKE2B_MAX_OUTPUT_SIZE);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    if(ret!=0)
    {
        hsecure_zero(buffer,sizeof(buffer));
        return -1;
    }

    uint8_t *current=output;
    memcpy(current,buffer,HBLAKE2B_MAX_OUTPUT_SIZE/2);
    current+=HBLAKE2B_MAX_OUTPUT_SIZE/2;
    size_t to_produce=output_length-HBLAKE2B_MAX_OUTPUT_SIZE/2;
    while(to_produce>HBLAKE2B_MAX_OUTPUT_SIZE)
    {
        memcpy(input_buffer,buffer,HBLAKE2B_MAX_OUTPUT_SIZE);
        if(hblake2b(input_buffer,HBLAKE2B_MAX_OUTPUT_SIZE,buffer,HBLAKE2B_MAX_OUTPUT_SIZE)!=0)
        {
            hsecure_zero(buffer,sizeof(buffer));
            hsecure_zero(input_buffer,sizeof(input_buffer));
            return -1;
        }
        memcpy(current,buffer,HBLAKE2B_MAX_OUTPUT_SIZE/2);
        current+=HBLAKE2B_MAX_OUTPUT_SIZE/2;
        to_produce-=HBLAKE2B_MAX_OUTPUT_SIZE/2;
    }
    memcpy(input_buffer,buffer,HBLAKE2B_MAX_OUTPUT_SIZE);
    if(hblake2b(input_buffer,HBLAKE2B_MAX_OUTPUT_SIZE,buffer,to_produce)!=0)
    {
        hsecure_zero(buffer,sizeof(buffer));
        hsecure_zero(input_buffer,sizeof(input_buffer));
        return -1;
    }
    memcpy(current,buffer,to_produce);
    hsecure_zero(buffer,sizeof(buffer));
    hsecure_zero(input_buffer,sizeof(input_buffer));
    return 0;
}

static void hargon2_load_block(hargon2_block_t *block,const uint8_t *input)
{
    for(size_t i=0; i<HARGON2_BLOCK_WORDS; i++)
    {
        block->v[i]=hargon2_load64(input+8*i);
    }
}

static void hargon2_store_block(uint8_t *output,const hargon2_block_t *block)
{
    for(size_t i=0; i<HARGON2_BLOCK_WORDS; i++)
    {
        hargon2_store64(output+8*i,block->v[i]);
    }
}

static int hargon2_initial_hash(uint8_t h0[64],const hargon2_params_t *params,uint32_t memory,uint32_t iterations,uint32_t output_length,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,const uint8_t *secret,size_t secret_length,const uint8_t *ad,size_t ad_length)
{
    hblake2b_context_t ctx;
    int ret=hblake2b_starts(&ctx,64);
    uint32_t values[7]=
    {
        params->lanes,
        output_length,
        memory,
        iterations,
        HARGON2_VERSION,
        (uint32_t)params->type,
        (uint32_t)password_length
    };
    for(size_t i=0; (ret==0)&&(i<sizeof(values)/sizeof(values[0])); i++)
    {
        uint8_t value[4];
        hargon2_store32(value,values[i]);
        ret=hblake2b_update(&ctx,value,sizeof(value));
    }
    if(ret==0)
    {
        ret=hblake2b_update(&ctx,password,password_length);
    }
    if(ret==0)
    {
        uint8_t value[4];
        hargon2_store32(value,(uint32_t)salt_length);
        ret=hblake2b_update(&ctx,value,sizeof(value));
    }
    if(ret==0)
    {
        ret=hblake2b_update(&ctx,salt,salt_length);
    }
    if(ret==0)
    {
        uint8_t value[4];
        hargon2_store32(value,(uint32_t)secret_length);
        ret=hblake2b_update(&ctx,value,sizeof(value));
    }
    if(ret==0)
    {
        ret=hblake2b_update(&ctx,secret,secret_length);
    }
    if(ret==0)
    {
        uint8_t value[4];
        hargon2_store32(value,(uint32_t)ad_length);
        ret=hblake2b_update(&ctx,value,sizeof(value));
    }
    if(ret==0)
    {
        ret=hblake2b_update(&ctx,ad,ad_length);
    }
    if(ret==0)
    {
        ret=hblake2b_finish(&ctx,h0,64);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}

static int hargon2_fill_first_blocks(const uint8_t h0[64],const hargon2_params_t *params,hargon2_block_t *memory)
{
    uint8_t seed[64+8];
    uint8_t block_bytes[HARGON2_BLOCK_SIZE];
    memcpy(seed,h0,64);
    int ret=0;
    for(uint32_t lane=0; (ret==0)&&(lane<params->lanes); lane++)
    {
        hargon2_store32(seed+64,0);
        hargon2_store32(seed+68,lane);
        ret=hargon2_blake2b_long(block_bytes,sizeof(block_bytes),seed,sizeof(seed));
        if(ret==0)
        {
            hargon2_load_block(&memory[(size_t)lane*params->lane_length+0],block_bytes);
        }
        if(ret==0)
        {
            hargon2_store32(seed+64,1);
            ret=hargon2_blake2b_long(block_bytes,sizeof(block_bytes),seed,sizeof(seed));
        }
        if(ret==0)
        {
            hargon2_load_block(&memory[(size_t)lane*params->lane_length+1],block_bytes);
        }
    }
    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(block_bytes,sizeof(block_bytes));
    return ret;
}

static int hargon2_finalize(const hargon2_params_t *params,const hargon2_block_t *memory,uint8_t *output,size_t output_length)
{
    hargon2_block_t block_hash;
    uint8_t block_bytes[HARGON2_BLOCK_SIZE];
    memcpy(&block_hash,&memory[params->lane_length-1],sizeof(block_hash));
    for(uint32_t lane=1; lane<params->lanes; lane++)
    {
        const hargon2_block_t *last=&memory[(size_t)lane*params->lane_length+params->lane_length-1];
        for(size_t i=0; i<HARGON2_BLOCK_WORDS; i++)
        {
            block_hash.v[i]^=last->v[i];
        }
    }
    hargon2_store_block(block_bytes,&block_hash);
    int ret=hargon2_blake2b_long(output,output_length,block_bytes,sizeof(block_bytes));
    hsecure_zero(&block_hash,sizeof(block_hash));
    hsecure_zero(block_bytes,sizeof(block_bytes));
    return ret;
}

int hargon2(hargon2_type_t type,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,const uint8_t *secret,size_t secret_length,const uint8_t *ad,size_t ad_length,uint32_t memory,uint32_t iterations,uint32_t parallelism,uint8_t *output,size_t output_length)
{
    if((type!=HARGON2_TYPE_D)&&(type!=HARGON2_TYPE_I)&&(type!=HARGON2_TYPE_ID))
    {
        return -1;
    }
    if((password==NULL)&&(password_length!=0))
    {
        return -1;
    }
    if((salt==NULL)||(salt_length<HARGON2_MIN_SALT_LENGTH)||(salt_length>HARGON2_MAX_INPUT_LENGTH))
    {
        return -1;
    }
    if((secret==NULL)&&(secret_length!=0))
    {
        return -1;
    }
    if((ad==NULL)&&(ad_length!=0))
    {
        return -1;
    }
    if((password_length>HARGON2_MAX_INPUT_LENGTH)||(secret_length>HARGON2_MAX_INPUT_LENGTH)||(ad_length>HARGON2_MAX_INPUT_LENGTH))
    {
        return -1;
    }
    if((parallelism==0)||(parallelism>HARGON2_MAX_PARALLELISM))
    {
        return -1;
    }
    if((iterations==0)||(iterations>HARGON2_MAX_ITERATIONS))
    {
        return -1;
    }
    if(memory>HARGON2_MAX_MEMORY)
    {
        return -1;
    }
    if((uint64_t)memory<(uint64_t)8*parallelism)
    {
        return -1;
    }
    if((output==NULL)||(output_length<4)||(output_length>HARGON2_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }

    hargon2_params_t params;
    memset(&params,0,sizeof(params));
    params.type=type;
    params.lanes=parallelism;
    params.passes=iterations;
    uint32_t memory_blocks=memory;
    if(memory_blocks<2*HARGON2_SYNC_POINTS*parallelism)
    {
        memory_blocks=2*HARGON2_SYNC_POINTS*parallelism;
    }
    params.segment_length=memory_blocks/(parallelism*HARGON2_SYNC_POINTS);
    params.memory_blocks=params.segment_length*parallelism*HARGON2_SYNC_POINTS;
    params.lane_length=params.segment_length*HARGON2_SYNC_POINTS;

    size_t memory_size=(size_t)params.memory_blocks*sizeof(hargon2_block_t);
    if(memory_size/sizeof(hargon2_block_t)!=(size_t)params.memory_blocks)
    {
        return -1;
    }
    hargon2_block_t *block_memory=(hargon2_block_t *)hmalloc(memory_size);
    if(block_memory==NULL)
    {
        return -1;
    }
    memset(block_memory,0,memory_size);

    uint8_t h0[64];
    int ret=hargon2_initial_hash(h0,&params,memory,iterations,(uint32_t)output_length,password,password_length,salt,salt_length,secret,secret_length,ad,ad_length);
    if(ret==0)
    {
        ret=hargon2_fill_first_blocks(h0,&params,block_memory);
    }
    if(ret==0)
    {
        for(uint32_t pass=0; (ret==0)&&(pass<params.passes); pass++)
        {
            for(uint8_t slice=0; (ret==0)&&(slice<HARGON2_SYNC_POINTS); slice++)
            {
                for(uint32_t lane=0; lane<params.lanes; lane++)
                {
                    hargon2_fill_segment(&params,block_memory,pass,lane,slice);
                }
            }
        }
    }
    if(ret==0)
    {
        ret=hargon2_finalize(&params,block_memory,output,output_length);
    }
    hsecure_zero(h0,sizeof(h0));
    hsecure_zero(block_memory,memory_size);
    hfree(block_memory);
    if(ret!=0)
    {
        hsecure_zero(output,output_length);
        return -1;
    }
    return 0;
}
