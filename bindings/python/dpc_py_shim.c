/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_py_shim.c
 *  @brief 面向 Python ctypes 联合仿真的稳定 C ABI 导出封装层。
 */
#include "L0/core/dpc_version.h"
#include "L2/ctrl/controller/dpc_2p2z_f32.h"
#include "L2/ctrl/controller/dpc_3p3z_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/pe/modulation/dpc_overmod_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L3/app/common/dpc_scope_f32.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"

#if defined(_WIN32)
#define DPC_PY_API __declspec(dllexport)
#else
#define DPC_PY_API __attribute__((visibility("default")))
#endif

DPC_PY_API uint32_t dpc_py_version_get(void)
{
    return dpc_version_get();
}

DPC_PY_API uint32_t dpc_py_sizeof_buck(void)
{
    return (uint32_t)sizeof(dpc_buck_f32_t);
}

DPC_PY_API uint32_t dpc_py_sizeof_scope(void)
{
    return (uint32_t)sizeof(dpc_scope_f32_t);
}

DPC_PY_API uint32_t dpc_py_sizeof_2p2z(void)
{
    return (uint32_t)sizeof(dpc_2p2z_f32_t);
}

DPC_PY_API uint32_t dpc_py_sizeof_overmod(void)
{
    return (uint32_t)sizeof(dpc_overmod_f32_t);
}

DPC_PY_API dpc_status_t dpc_py_2p2z_init(dpc_2p2z_f32_t *ctrl, const dpc_f32_t b[3], const dpc_f32_t a[2],
                                         dpc_f32_t out_min, dpc_f32_t out_max)
{
    dpc_2p2z_cfg_f32_t cfg;
    cfg.b[0]    = b[0];
    cfg.b[1]    = b[1];
    cfg.b[2]    = b[2];
    cfg.a[0]    = a[0];
    cfg.a[1]    = a[1];
    cfg.out_min = out_min;
    cfg.out_max = out_max;
    return dpc_2p2z_init_f32(ctrl, &cfg);
}

DPC_PY_API dpc_f32_t dpc_py_2p2z_run(dpc_2p2z_f32_t *ctrl, dpc_f32_t error)
{
    return dpc_2p2z_run_f32(ctrl, error);
}

DPC_PY_API dpc_status_t dpc_py_buck_voltage_init(dpc_buck_f32_t *buck, dpc_f32_t ts, dpc_f32_t slew,
                                                 dpc_f32_t v_in_min, dpc_f32_t v_in_max, dpc_f32_t v_out_trip,
                                                 dpc_f32_t current_trip, const dpc_f32_t b[3], const dpc_f32_t a[2],
                                                 dpc_f32_t duty_min, dpc_f32_t duty_max)
{
    dpc_buck_cfg_f32_t cfg = {0};
    cfg.mode               = DPC_BUCK_VOLTAGE_MODE;
    cfg.ts                 = ts;
    cfg.slew               = slew;
    cfg.v_in_min           = v_in_min;
    cfg.v_in_max           = v_in_max;
    cfg.v_out_trip         = v_out_trip;
    cfg.current_trip       = current_trip;
    cfg.voltage.b[0]       = b[0];
    cfg.voltage.b[1]       = b[1];
    cfg.voltage.b[2]       = b[2];
    cfg.voltage.a[0]       = a[0];
    cfg.voltage.a[1]       = a[1];
    cfg.voltage.out_min    = duty_min;
    cfg.voltage.out_max    = duty_max;
    return dpc_buck_init_f32(buck, &cfg);
}

DPC_PY_API void dpc_py_buck_fast_step(dpc_buck_f32_t *buck, dpc_f32_t vin, dpc_f32_t vout, dpc_f32_t il,
                                      dpc_f32_t reference, uint32_t sample_valid, uint32_t enable,
                                      dpc_f32_t out_floats[3], uint32_t out_flags[2])
{
    const dpc_buck_in_f32_t in = {vin, vout, il, reference, sample_valid, enable};
    dpc_buck_out_f32_t      out;
    dpc_buck_fast_step_f32(buck, &in, &out);
    out_floats[0] = out.duty;
    out_floats[1] = out.ramp_ref;
    out_floats[2] = out.current_ref;
    out_flags[0]  = out.pwm_enable;
    out_flags[1]  = out.faults;
}

DPC_PY_API dpc_status_t dpc_py_overmod_svpwm(dpc_overmod_f32_t *om, dpc_f32_t max_mi, uint16_t enable_mode2,
                                             dpc_f32_t alpha, dpc_f32_t beta, dpc_f32_t guard,
                                             dpc_f32_t duty_out[3], uint16_t *region_out)
{
    const dpc_overmod_cfg_f32_t cfg = {max_mi, enable_mode2, 0u};
    dpc_status_t                st  = dpc_overmod_init_f32(om, &cfg);
    if (st != DPC_OK)
    {
        return st;
    }
    const dpc_ab_f32_t    req = {alpha, beta};
    dpc_overmod_out_f32_t om_out;
    st = dpc_overmod_run_f32(om, &req, &om_out);
    if (st != DPC_OK)
    {
        return st;
    }
    dpc_abc_f32_t duty;
    st = dpc_svpwm_run_checked_f32(&om_out.out, guard, DPC_SVPWM_MODE_7SEG, &duty);
    if (st != DPC_OK)
    {
        return st;
    }
    duty_out[0] = duty.a;
    duty_out[1] = duty.b;
    duty_out[2] = duty.c;
    *region_out = om_out.region;
    return DPC_OK;
}

DPC_PY_API dpc_status_t dpc_py_scope_init_arm(dpc_scope_f32_t *scope, dpc_f32_t level, uint32_t depth,
                                              uint32_t pre_trigger, uint32_t decimation, uint16_t channels,
                                              uint16_t trig_ch, uint16_t trig_mode)
{
    const dpc_scope_cfg_f32_t cfg = {level, depth, pre_trigger, decimation, channels, trig_ch, trig_mode, 0u};
    const dpc_status_t        st  = dpc_scope_init_f32(scope, &cfg);
    if (st != DPC_OK)
    {
        return st;
    }
    return dpc_scope_arm_f32(scope);
}

DPC_PY_API dpc_status_t dpc_py_scope_push(dpc_scope_f32_t *scope, const dpc_f32_t *samples)
{
    return dpc_scope_push_f32(scope, samples);
}

DPC_PY_API uint16_t dpc_py_scope_state(const dpc_scope_f32_t *scope)
{
    return scope->state;
}

DPC_PY_API dpc_status_t dpc_py_scope_read(const dpc_scope_f32_t *scope, uint32_t index, uint16_t channel,
                                          dpc_f32_t *value)
{
    return dpc_scope_read_f32(scope, index, channel, value);
}
