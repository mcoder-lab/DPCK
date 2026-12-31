/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_epwm.c
 * @brief   TI TMS320F2837xS 多相交错锁相零毛刺 ePWM 与异步 TripZone 硬封波参考驱动实现。
 */
#include "dpc_f2837xs_epwm.h"
#include "dpc_f2837xs_sys.h"
#include <stddef.h>

void dpc_f2837xs_epwm_route_sync_from_epwm1(void)
{
    DPC_C28X_EALLOW();
    DPC_HWREG(DPC_F2837XS_SYNC_SOC_BASE + DPC_F2837XS_SYNC_SELECT_O) &= ~UINT32_C(0x0000003F);
    DPC_C28X_EDIS();
}

void dpc_f2837xs_epwm_cfg_sync_bridge(uint32_t base, uint16_t tbprd, uint16_t is_root_master)
{
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBPRD_O)    = tbprd;
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBPHS_HI_O) = UINT16_C(0);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBCTR_O)    = UINT16_C(0);
    const uint16_t synco                           = (is_root_master != 0u) ? (UINT16_C(1) << 4u) : UINT16_C(0);
    const uint16_t phsen                           = (is_root_master != 0u) ? UINT16_C(0) : UINT16_C(0x0004);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBCTL_O)    = UINT16_C(0xA002) | synco | phsen;
}

void dpc_f2837xs_epwm_cfg_half_bridge(const dpc_f2837xs_epwm_phase_cfg_t *cfg)
{
    if (cfg == NULL)
    {
        return;
    }
    const uint32_t base   = cfg->base;
    const uint16_t phsdir = (cfg->count_up_on_sync != 0u) ? UINT16_C(0x2000) : UINT16_C(0x0000);
    const uint16_t tbctl  = UINT16_C(0x8006) | phsdir;

    /* 时基冻结期间先以立即模式预装活动 TBPRD，再切回影子模式，避免大相移从核首轮等不到 CTR==0。 */
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBCTL_O)    = tbctl | DPC_F2837XS_EPWM_TBCTL_PRDLD;
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBPRD_O)    = cfg->tbprd;
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBPHS_HI_O) = cfg->phase_ticks;
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBCTR_O)    = cfg->phase_ticks;
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBCTL_O)    = tbctl;
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBPRD_O)    = cfg->tbprd;

    /* 双边（CTR==0 与 CTR==PRD）影子装载 CMPA，初始置 TBPRD+1 全关断。 */
    DPC_HWREGH(base + DPC_F2837XS_EPWM_CMPCTL_O)  = UINT16_C(0x0002);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_CMPA_HI_O) = cfg->tbprd + UINT16_C(1);

    /* 波谷静默对称调制：上管高电平居中于波峰 TBPRD，波谷 CTR==0 处于下管稳态导通区供无干扰 ADC 采样。 */
    DPC_HWREGH(base + DPC_F2837XS_EPWM_AQCTLA_O)  = (UINT16_C(1) << 6u) | (UINT16_C(2) << 4u) | UINT16_C(1);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_AQCSFRC_O) = UINT16_C(0x0001);

    /* 高有效互补死区（Active High Complementary）。 */
    DPC_HWREGH(base + DPC_F2837XS_EPWM_DBCTL_O) = UINT16_C(0x000B);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_DBRED_O) = cfg->deadtime_ticks;
    DPC_HWREGH(base + DPC_F2837XS_EPWM_DBFED_O) = cfg->deadtime_ticks;

    /* 预选波谷 CTR==0 为 SOCA 事件源，暂不使能 SOCAEN，待多相时基稳定后统一开放。 */
    DPC_HWREGH(base + DPC_F2837XS_EPWM_ETSEL_O) = UINT16_C(0x0100);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_ETPS_O)  = UINT16_C(0x0100);

    /* Digital Compare TRIP4 (CMPSS 汇总) + 低有效 TZ1 异步无时钟延迟单次锁存硬封波，跳闸后 A/B 双路强制拉低。 */
    DPC_C28X_EALLOW();
    DPC_HWREGH(base + DPC_F2837XS_EPWM_DCAHTRIPSEL_O) = UINT16_C(0x0008);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_DCTRIPSEL_O)   = UINT16_C(0x000F);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TZDCSEL_O)     = UINT16_C(0x0002);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_DCACTL_O)      = UINT16_C(0x0002);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TZSEL_O)       = UINT16_C(0x4100);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TZCTL_O)       = UINT16_C(0x002A);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TZFRC_O)       = DPC_F2837XS_EPWM_TZ_OST;
    DPC_C28X_EDIS();
}

void dpc_f2837xs_epwm_cfg_aux_single(uint32_t base, uint16_t tbprd)
{
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBPRD_O)    = tbprd;
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBPHS_HI_O) = UINT16_C(0);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBCTR_O)    = UINT16_C(0);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_TBCTL_O)    = UINT16_C(0x8032);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_CMPCTL_O)   = UINT16_C(0x0002);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_CMPA_HI_O)  = tbprd + UINT16_C(1);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_AQCTLA_O)   = (UINT16_C(1) << 6u) | (UINT16_C(2) << 4u) | UINT16_C(1);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_DBCTL_O)    = UINT16_C(0x0000);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_AQCSFRC_O)  = UINT16_C(0x0001);
}

void dpc_f2837xs_epwm_set_aux_duty(uint32_t base, uint16_t tbprd, const dpc_f2837xs_epwm_phase_cfg_t *unused_cfg,
                                   dpc_f32_t duty, dpc_f32_t max_duty)
{
    (void)unused_cfg;
    if (duty <= 0.001f)
    {
        DPC_HWREGH(base + DPC_F2837XS_EPWM_CMPA_HI_O) = tbprd + UINT16_C(1);
        DPC_HWREGH(base + DPC_F2837XS_EPWM_AQCSFRC_O) = UINT16_C(0x0001);
        return;
    }
    DPC_HWREGH(base + DPC_F2837XS_EPWM_CMPA_HI_O) = dpc_f2837xs_epwm_duty_to_cmpa(duty, max_duty, tbprd);
    DPC_HWREGH(base + DPC_F2837XS_EPWM_AQCSFRC_O) = UINT16_C(0x0000);
}

void dpc_f2837xs_epwm_start_timebase_and_soca(const uint32_t *phase_bases, uint16_t phase_count, uint32_t warmup_us)
{
    DPC_C28X_EALLOW();
    DPC_HWREG(DPC_F2837XS_CPUSYS_BASE + DPC_F2837XS_SYS_PCLKCR0_O) |= DPC_F2837XS_PCLKCR0_TBCLK;
    DPC_C28X_EDIS();

    if (warmup_us > 0u)
    {
        dpc_f2837xs_sys_delay_us(warmup_us);
    }
    if (phase_bases == NULL)
    {
        return;
    }
    DPC_C28X_EALLOW();
    for (uint16_t i = 0u; i < phase_count; ++i)
    {
        DPC_HWREGH(phase_bases[i] + DPC_F2837XS_EPWM_ETSEL_O) |= UINT16_C(0x0800);
    }
    DPC_C28X_EDIS();
}

uint16_t dpc_f2837xs_epwm_any_tripped(const uint32_t *phase_bases, uint16_t phase_count)
{
    if (phase_bases == NULL)
    {
        return 1u;
    }
    uint16_t mask = 0u;
    for (uint16_t i = 0u; i < phase_count; ++i)
    {
        mask |= (DPC_HWREGH(phase_bases[i] + DPC_F2837XS_EPWM_TZFLG_O) & UINT16_C(0x000C));
    }
    return (uint16_t)((mask != 0u) ? 1u : 0u);
}

void dpc_f2837xs_epwm_force_ost_all(const uint32_t *phase_bases, uint16_t phase_count)
{
    if (phase_bases == NULL)
    {
        return;
    }
    DPC_C28X_EALLOW();
    for (uint16_t i = 0u; i < phase_count; ++i)
    {
        DPC_HWREGH(phase_bases[i] + DPC_F2837XS_EPWM_TZFRC_O) = DPC_F2837XS_EPWM_TZ_OST;
    }
    DPC_C28X_EDIS();
}

void dpc_f2837xs_epwm_clear_trip_sources(const uint32_t *phase_bases, uint16_t phase_count)
{
    if (phase_bases == NULL)
    {
        return;
    }
    DPC_C28X_EALLOW();
    for (uint16_t i = 0u; i < phase_count; ++i)
    {
        DPC_HWREGH(phase_bases[i] + DPC_F2837XS_EPWM_TZOSTCLR_O) = DPC_F2837XS_EPWM_TZOST_SOURCES;
        DPC_HWREGH(phase_bases[i] + DPC_F2837XS_EPWM_TZCLR_O)    = DPC_F2837XS_EPWM_TZ_DCAEVT1;
    }
    DPC_C28X_EDIS();
}
