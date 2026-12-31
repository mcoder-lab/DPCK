/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_cmpss.c
 * @brief   TI TMS320F2837xS 片内 CMPSS 极限模拟保护与 EPWM X-BAR TRIP4 驱动实现。
 */
#include "dpc_f2837xs_cmpss.h"
#include "dpc_f2837xs_sys.h"
#include <stddef.h>

static void dpc_priv_f2837xs_cmpss_cfg_one(uint32_t base, uint16_t dac_hi_code)
{
    DPC_HWREGH(base + DPC_F2837XS_CMPSS_COMPDACCTL_O) = UINT16_C(0x0000);
    DPC_HWREGH(base + DPC_F2837XS_CMPSS_DACHVALS_O)   = dac_hi_code & UINT16_C(0x0FFF);
    DPC_HWREGH(base + DPC_F2837XS_CMPSS_COMPHYSCTL_O) = UINT16_C(0x0002);

    /* 200 MHz 数字多数表决滤波器：32 个连续采样窗口中满 24 票有效才输出跳闸（约 160 ns 抗开关换流毛刺）。 */
    DPC_HWREGH(base + DPC_F2837XS_CMPSS_CTRIPHCLK_O)  = UINT16_C(0);
    DPC_HWREGH(base + DPC_F2837XS_CMPSS_CTRIPHFIL_O)  = (UINT16_C(24) << 9u) | (UINT16_C(31) << 4u);
    DPC_HWREGH(base + DPC_F2837XS_CMPSS_CTRIPHFIL_O) |= UINT16_C(0x8000);

    DPC_HWREGH(base + DPC_F2837XS_CMPSS_COMPCTL_O)    = UINT16_C(0x8008);
    DPC_HWREGH(base + DPC_F2837XS_CMPSS_COMPSTSCLR_O) = UINT16_C(0x0202);
}

void dpc_f2837xs_cmpss_init_high_channels(const dpc_f2837xs_cmpss_chan_t *chans, uint16_t count,
                                          uint16_t route_to_trip4)
{
    if (chans == NULL)
    {
        return;
    }
    DPC_C28X_EALLOW();
    for (uint16_t i = 0u; i < count; ++i)
    {
        dpc_priv_f2837xs_cmpss_cfg_one(chans[i].cmpss_base, chans[i].dac_hi_code);
    }
    DPC_C28X_EDIS();

    dpc_f2837xs_sys_delay_us(UINT32_C(50));
    dpc_f2837xs_cmpss_clear_latched(chans, count);

    uint32_t enable_mask = UINT32_C(0);
    if (route_to_trip4 != 0u)
    {
        for (uint16_t i = 0u; i < count; ++i)
        {
            enable_mask |= (UINT32_C(1) << (chans[i].xbar_mux_index & UINT16_C(0x1F)));
        }
    }
    DPC_C28X_EALLOW();
    DPC_HWREG(DPC_F2837XS_EPWM_XBAR_BASE + DPC_F2837XS_EPWMXBAR_TRIP4MUX0_O)   = UINT32_C(0);
    DPC_HWREG(DPC_F2837XS_EPWM_XBAR_BASE + DPC_F2837XS_EPWMXBAR_TRIP4ENABLE_O) = enable_mask;
    DPC_C28X_EDIS();
}

uint32_t dpc_f2837xs_cmpss_get_latched(const dpc_f2837xs_cmpss_chan_t *chans, uint16_t count)
{
    if (chans == NULL)
    {
        return 0u;
    }
    uint32_t mask = 0u;
    for (uint16_t i = 0u; i < count; ++i)
    {
        if ((DPC_HWREGH(chans[i].cmpss_base + DPC_F2837XS_CMPSS_COMPSTS_O) & UINT16_C(0x0003)) != 0u)
        {
            mask |= chans[i].status_bit;
        }
    }
    return mask;
}

void dpc_f2837xs_cmpss_clear_latched(const dpc_f2837xs_cmpss_chan_t *chans, uint16_t count)
{
    if (chans == NULL)
    {
        return;
    }
    DPC_C28X_EALLOW();
    for (uint16_t i = 0u; i < count; ++i)
    {
        DPC_HWREGH(chans[i].cmpss_base + DPC_F2837XS_CMPSS_COMPSTSCLR_O) = UINT16_C(0x0202);
    }
    DPC_C28X_EDIS();
}
