/***************************************************************
 * Name:      hkeccak.h
 * Purpose:   声明内部共享的Keccak-p[1600]置换与sponge接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HKECCAK_H__
#define __HKECCAK_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HKECCAK_STATE_LANES 25

/*
 * Keccak-p[1600,rounds]置换，rounds取值范围1~24。
 * rounds为24时即为Keccak-f[1600]（SHA-3/SHAKE使用），
 * rounds为12时即为TurboSHAKE/KangarooTwelve使用的Keccak-p[1600,12]。
 * 状态按小端字节序映射到state[25]。
 */
void hkeccak_p1600(uint64_t state[HKECCAK_STATE_LANES],unsigned int rounds);

/*
 * 通用Keccak sponge上下文。
 * 主要用于cSHAKE、TurboSHAKE与KangarooTwelve，不对外暴露为公共摘要接口。
 */
typedef struct hkeccak_sponge
{
    uint64_t state[HKECCAK_STATE_LANES];
    size_t index;
    size_t rate;
    uint8_t pad;
    uint8_t rounds;
    bool finalized;
} hkeccak_sponge_t;

/** \brief 初始化sponge
 *
 * \param ctx hkeccak_sponge_t* sponge上下文
 * \param rate size_t 速率（字节，8的整数倍，8~200）
 * \param pad uint8_t 域分隔字节
 * \param rounds unsigned int 置换轮数（1~24）
 * \return int 0=未出错
 *
 */
int hkeccak_sponge_init(hkeccak_sponge_t *ctx,size_t rate,uint8_t pad,unsigned int rounds);

/** \brief 吸收数据
 *
 * \param ctx hkeccak_sponge_t* sponge上下文
 * \param input const uint8_t* 输入数据，ilen为0时可为NULL
 * \param ilen size_t 输入长度
 * \return int 0=未出错
 *
 */
int hkeccak_sponge_absorb(hkeccak_sponge_t *ctx,const uint8_t *input,size_t ilen);

/** \brief 完成吸收（填充pad10*1并置换）
 *
 * \param ctx hkeccak_sponge_t* sponge上下文
 * \return int 0=未出错
 *
 */
int hkeccak_sponge_finish(hkeccak_sponge_t *ctx);

/** \brief 挤压输出，可多次调用
 *
 * \param ctx hkeccak_sponge_t* sponge上下文
 * \param output uint8_t* 输出数据，olen为0时可为NULL
 * \param olen size_t 输出长度
 * \return int 0=未出错
 *
 */
int hkeccak_sponge_squeeze(hkeccak_sponge_t *ctx,uint8_t *output,size_t olen);

#ifdef __cplusplus
}
#endif
#endif
