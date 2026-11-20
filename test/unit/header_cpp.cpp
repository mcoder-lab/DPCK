/* SPDX-License-Identifier: Apache-2.0 */
/** @file header_cpp.cpp
 *  @brief 验证 C++ 应用用 C 链接约定调用 DPCK。
 */
#include "dpck.h"
#include "L0/core/dpc_finite.h"

int main()
{
#if DPC_CFG_MOD_PI
    dpc_pi_f32_t           pi{};
    const dpc_pi_cfg_f32_t cfg{0.5f, 1.0f, 0.125f, -1.0f, 1.0f};
    return dpc_pi_init_f32(&pi, &cfg) == DPC_OK && dpc_isfinite_f32(dpc_pi_run_f32(&pi, 0.0f)) ? 0 : 1;
#else
    /* 单独选中非 PI 模块时，仍验证公共 C++ 头和 L0 ABI。 */
    return dpc_isfinite_f32(1.0f) ? 0 : 1;
#endif
}
