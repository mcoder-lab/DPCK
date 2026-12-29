/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief PMSM 离线参数辨识（Rs / Ld / Lq / ψf）与电流环 PI 自动整定
 *  @details 零外部 SDK 依赖，遵循 dpc_app_iface.h 契约，可直出至 Host / STM32 / F28377S / Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

static dpc_motor_id_f32_t s_motor_id;

dpc_status_t dpck_app_init(void)
{
    const dpc_motor_id_cfg_f32_t cfg = {50.0e-6f, 0.3f, 15.0f, 20.0f, 10.0f, 40.0f, 5.0f, 0.1f, 1.0f, 48u};
    if (dpc_motor_id_init_f32(&s_motor_id, &cfg) != DPC_OK)
    {
        return DPC_ERR_RANGE;
    }
    return dpc_motor_id_begin_f32(&s_motor_id, DPC_MOTOR_ID_RS);
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    /* [BSP HOOK] 按 RS -> LD -> LQ -> FLUX 阶段注入实测 vd/vq/id/iq，完成后调 dpc_motor_id_autotune_current_f32 */
    const dpc_f32_t           id_m = (fbk > 0.1f) ? fbk : 2.0f;
    const dpc_f32_t           vd_m = (ref > 0.1f) ? ref : (0.35f * id_m);
    dpc_motor_id_sample_f32_t s    = {0};
    s.id                           = id_m;
    s.vd                           = vd_m;
    s.valid                        = 1u;
    const dpc_status_t st          = dpc_motor_id_sample_f32(&s_motor_id, &s);
    if (faults_out != NULL)
    {
        *faults_out = (st == DPC_OK) ? 0u : 1u;
    }
    return vd_m;
}

const char *dpck_app_title(void)
{
    return "DPCK_MOTOR_ID";
}
