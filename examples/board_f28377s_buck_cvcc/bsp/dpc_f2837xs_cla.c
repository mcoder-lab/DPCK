/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_cla.c
 * @brief   TI TMS320F2837xS CLA1 初始化与 LSx RAM 权限配置实现。
 */
#include "dpc_f2837xs_cla.h"

#if defined(__TMS320C28XX__)
extern uint16_t Cla1ProgLoadStart;
extern uint16_t Cla1ProgLoadSize;
extern uint16_t Cla1ProgRunStart;
extern uint16_t Cla1ConstLoadStart;
extern uint16_t Cla1ConstLoadSize;
extern uint16_t Cla1ConstRunStart;
#endif

void dpc_f2837xs_cla_init_task1(dpc_f2837xs_cla_task_fn_t task1_fn, uint32_t trig_src, uint16_t unused_flag)
{
    (void)unused_flag;
    DPC_C28X_EALLOW();
    /* 硬件清零 LS0 (0x008000..0x0087FF) 作为 CLA1 独占数据区 Cla1Data。 */
    DPC_HWREG(DPC_F2837XS_MEMCFG_BASE + DPC_F2837XS_MEM_LSXINIT_O) = UINT32_C(0x00000001);
    uint32_t guard                                                 = UINT32_C(10000);
    while (((DPC_HWREG(DPC_F2837XS_MEMCFG_BASE + DPC_F2837XS_MEM_LSXINITDONE_O) & UINT32_C(1)) == 0u) && (guard > 0u))
    {
        --guard;
    }
    DPC_C28X_EDIS();

#if defined(__TMS320C28XX__)
    const uintptr_t load_addr  = (uintptr_t)&Cla1ProgLoadStart;
    const uintptr_t run_addr   = (uintptr_t)&Cla1ProgRunStart;
    const uintptr_t size_words = (uintptr_t)&Cla1ProgLoadSize;
    if ((load_addr != run_addr) && (size_words > 0u))
    {
        const uint16_t *src = &Cla1ProgLoadStart;
        uint16_t       *dst = &Cla1ProgRunStart;
        for (uintptr_t idx = 0u; idx < size_words; ++idx)
        {
            dst[idx] = src[idx];
        }
    }

    const uintptr_t const_load  = (uintptr_t)&Cla1ConstLoadStart;
    const uintptr_t const_run   = (uintptr_t)&Cla1ConstRunStart;
    const uintptr_t const_words = (uintptr_t)&Cla1ConstLoadSize;
    if ((const_load != const_run) && (const_words > 0u))
    {
        const uint16_t *src = &Cla1ConstLoadStart;
        uint16_t       *dst = &Cla1ConstRunStart;
        for (uintptr_t idx = 0u; idx < const_words; ++idx)
        {
            dst[idx] = src[idx];
        }
    }
#endif

    DPC_C28X_EALLOW();
    /* 将 LS0..LS5 全部映射至 CLA1 共享空间：LS0 为 CLA 数据 RAM (bit0=0)，连续的 LS1..LS5 (20 KB) 为 CLA 程序 RAM (0x003E)。 */
    const uint32_t ls_owner_mask = UINT32_C(0x0FFF);
    const uint32_t ls_prog_mask  = UINT32_C(0x003F);
    const uint32_t ls_cla_owner  = UINT32_C(0x0555);
    const uint32_t ls_cla_prog   = UINT32_C(0x003E);

    DPC_HWREG(DPC_F2837XS_MEMCFG_BASE + DPC_F2837XS_MEM_LSXMSEL_O) =
        (DPC_HWREG(DPC_F2837XS_MEMCFG_BASE + DPC_F2837XS_MEM_LSXMSEL_O) & ~ls_owner_mask) | ls_cla_owner;
    DPC_HWREG(DPC_F2837XS_MEMCFG_BASE + DPC_F2837XS_MEM_LSXCLAPGM_O) =
        (DPC_HWREG(DPC_F2837XS_MEMCFG_BASE + DPC_F2837XS_MEM_LSXCLAPGM_O) & ~ls_prog_mask) | ls_cla_prog;

    DPC_HWREGH(DPC_F2837XS_CLA1_BASE + DPC_F2837XS_CLA_MCTL_O) = UINT16_C(0x0001);
    DPC_C28X_NOP();
    DPC_C28X_NOP();
    DPC_HWREGH(DPC_F2837XS_CLA1_BASE + DPC_F2837XS_CLA_MVECT1_O) = (uint16_t)((uintptr_t)task1_fn & UINT32_C(0xFFFF));

    DPC_HWREG(DPC_F2837XS_DMACLASRCSEL_BASE + DPC_F2837XS_CLASRC_TASKSRCSEL1_O) =
        (DPC_HWREG(DPC_F2837XS_DMACLASRCSEL_BASE + DPC_F2837XS_CLASRC_TASKSRCSEL1_O) & ~UINT32_C(0x000000FF)) |
        (trig_src & UINT32_C(0xFF));
    DPC_HWREGH(DPC_F2837XS_CLA1_BASE + DPC_F2837XS_CLA_MICLR_O)    = UINT16_C(0x00FF);
    DPC_HWREGH(DPC_F2837XS_CLA1_BASE + DPC_F2837XS_CLA_MICLROVF_O) = UINT16_C(0x00FF);
    DPC_HWREGH(DPC_F2837XS_CLA1_BASE + DPC_F2837XS_CLA_MIER_O)     = UINT16_C(0x0001);
    DPC_C28X_EDIS();
}
