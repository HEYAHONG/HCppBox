/***************************************************************
 * Name:      hecdsa256_brainpool256r1.c
 * Purpose:   实现brainpoolP256r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa256_brainpool256r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa256_curve_t hecdsa256_curve_brainpoolP256r1=
{
    /*
     * p，低位在前
     */
    {
        0x2013481D1F6E5377ull, 0x6E3BF623D5262028ull, 0x3E660A909D838D72ull, 0xA9FB57DBA1EEA9BCull
    },
    /*
     * a的相反数
     */
    {
        0x36C8FCD82C3D9D9Eull, 0x72BBA062AE49C3BBull, 0x4F6F95605C088D8Aull, 0x2CA14E65A5C27964ull
    },
    /*
     * b,低位在前
     */
    {
        0x6BCCDC18FF8C07B6ull, 0x958416295CF7E1CEull, 0xF330B5D9BBD77CBFull, 0x26DC5C6CE94A4B44ull
    },
    /*
     * n,低位在前
     */
    {
        0x901E0E82974856A7ull, 0x8C397AA3B561A6F7ull, 0x3E660A909D838D71ull, 0xA9FB57DBA1EEA9BCull
    },
    /*
     * x,低位在前
     */
    {
        0x3A4453BD9ACE3262ull, 0xB9DE27E1E3BD23C2ull, 0x2C4B482FFC81B7AFull, 0x8BD2AEB9CB7E57CBull
    },
    /*
     * y,低位在前
     */
    {
        0x5C1D54C72F046997ull, 0xC27745132DED8E54ull, 0x97F8461A14611DC9ull, 0x547EF835C3DAC4FDull
    }
};
