/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_app_iface.h
 *  @brief DPCK 统一应用示例接口契约（Host / STM32 / TI F28377S / Xilinx Zynq-7000 共用）。
 *  @details
 *    所有位于 examples/apps/ 下的单拓扑示例均实现本头文件定义的 3 个无外部 SDK 依赖接口，
 *    各平台薄启动壳（examples/launchers/）仅负责硬件看门狗/定时器/中断挂载并调用本契约。
 */
#ifndef DPC_APP_IFACE_H
#define DPC_APP_IFACE_H

#include "dpck.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 初始化所选拓扑控制实例、保护阈值与运行框架。
 *  @return DPC_OK 成功；非零状态码表示参数配置或初始化失败。
 */
dpc_status_t dpck_app_init(void);

/** @brief 快环单拍执行（中断或仿真步进调用）。
 *  @param[in]  ref        给定目标值（传 0 表示使用该拓扑默认额定给定）。
 *  @param[in]  fbk        主控量反馈值（电压/转速等；传入实测 ADC 物理量）。
 *  @param[out] faults_out 可选锁存故障掩码输出指针（可为 NULL）。
 *  @return 本拍主控制输出（占空比 / 开关频率 / 移相角 / 调制量）。
 */
dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out);

/** @brief 返回当前示例的简短英文/ASCII 标题（供串口/控制台日志打印）。 */
const char *dpck_app_title(void);

#ifdef __cplusplus
}
#endif
#endif
