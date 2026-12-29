# L3 公共运行框架全套串联示范工程（`host_common_framework`）

本示例手把手演示如何将 **DPCK L3 `app/common` 全部 6 个公共运行框架** 串联成一套可直接移植到 MCU/DSP 的标准工程骨架，并驱动一个真实的 `48V -> 12V -> 15V` 同步 Buck 闭环对象。

## 串联架构一览

```text
+------------------------------------------------------------------------------+
|  100 kHz 主 PWM 中断（fast_isr_tick）                                         |
|   1) dpc_param_shadow_consume() : 无锁读取后台发布的电压给定 (12V -> 15V)     |
|   2) dpc_ratediv_step()         : 错峰分频调度 10 kHz 外环与 1 kHz 序控       |
|   3) dpc_seq_step()             : 电源上电时序 (INIT->SELF_TEST->PRECHARGE    |
|                                   ->SOFTSTART->RUN->FAULT->RECOVERY->STOP)   |
|   4) dpc_app_lifecycle_step()   : 统一生命周期状态机 + dpc_app_pwm_permitted() |
|   5) dpc_fsm_step()             : 表驱动业务模式状态机 (STANDBY/NORMAL/ECO)    |
|   6) dpc_buck_fast_step_f32()   : 同步 Buck 闭环控制（仅在许可发波时使能）     |
|   7) dpc_scope_push_f32()       : 3 通道上升沿触发录波，抓拍 12V->15V 阶跃    |
+------------------------------------------------------------------------------+
```

## 编译与运行

```bash
# 1. 构建并安装 DPCK（需开启 L3 common 与 APP_BUCK，host_all_defconfig 已全部开启）
cmake -S . -B build/host-all -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/host-all --target dpck --parallel 4
cmake --install build/host-all --prefix build/dpck-install

# 2. 独立构建并运行本示例
cmake -S examples/host_common_framework -B build/ex_common -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/ex_common --parallel 4
./build/ex_common/dpck_host_common_framework build/ex_common

# 3. 可选：用上位机工具把录波帧渲染成交互式 HTML 波形图
PYTHONPATH=tools python -m dpck_tools.debug scope build/ex_common/common_scope.dpck \
    --ch-names Vout,Vref,IL --out-html build/ex_common/common_scope.html
```
