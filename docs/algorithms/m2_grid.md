# M2 第一组：电网同步与测量基础算法

> 状态：**M2_GRID 软件切片**；尚非完整 M2 交付。PFC、无感 FOC、f64 全量、PR/Notch/ATO 和物理目标板验收仍待后续。

## 运行边界

五个新模块均位于 L2，通过 `dpck.h` 或精度专用头文件使用。实例只能由一个执行上下文写入。初始化 CPU 检查参数并预计算系数；实时入口要求输入有限、量程合法。无动态内存、循环迭代、PWM 或 ADC 寄存器访问。

电网欠压/过压、失锁、采样无效、硬件过流和门极互锁必须由 BSP 实现。本阶段未提供可直接使能高压功率级的“锁定”信号。项目 D4.2 对高压调试要求独立安全评估、隔离供电与差分测量。

## SRF-PLL

`include/L2/ctrl/observer/dpc_srf_pll_f32.h` 接收归一化正交输入 `alpha=cos(theta_grid)`、`beta=sin(theta_grid)`。Park-q 误差为 `q = -alpha*sin(theta_hat) + beta*cos(theta_hat)`。PI 产生相对于 `omega_nom` 的频率偏移，受 `[omega_min,omega_max]` 限制，再按 `theta += Ts*omega` 积分并回绕至 `[0,2π)`。

限制：`1e-6 <= Ts <= 1e-3` s、`0 < omega_min < omega_nom < omega_max <= 1000` rad/s；`kp,ki` 非负且分别不大于 `1e5` 和 `1e6`。角度单拍仅一次回绕。PI 条件积分抗饱和，计算输入幅值偏离 1 pu 会影响闭环带宽；本模块没有失锁判断。

## SOGI-PLL

`include/L2/ctrl/observer/dpc_sogi_pll_f32.h` 将单相电压乘 `input_scale` 转为标幺输入 `u`，双线性离散状态满足 `alpha_dot=k*w0*(u-alpha)-w0*beta`、`beta_dot=w0*alpha`。令 `q=w0*Ts/2`、`g=k*q`、`D=1+g+q²`：

- `alpha_new = ((1-g-q²)*alpha - 2*q*beta + g*(u_old+u_new)) / D`
- `beta_new = (2*q*alpha + (1+g-q²)*beta + g*q*(u_old+u_new)) / D`

六个离散系数仅在 init 计算，热点运算无除法。`0 < k <= 3`，`Ts*omega_nom <= 0.5`，输入缩放后应约处于 `[-2,2]`。**SOGI 中心频率固定为标称值**：51 Hz 对 50 Hz 会存在非零稳态相位偏差，实际 PFC 需补频率自适应、失锁/幅值检测及闭环验证。

## RMS 与单相功率

`dpc_rms_f32.h` 使用指数平方平均 `m2 += alpha*(x*x-m2)`，其中 `alpha=Ts/(Ts+tau)`；快速路径只平方和更新，`dpc_rms_value_f32()` 在慢速路径求平方根。

`dpc_power_f32.h` 对 `v*i`、`v²`、`i²` 分别进行相同指数平均。慢速读取计算 `P`、`Vrms`、`Irms`、`S=Vrms*Irms`、`PF=clamp(P/S,-1,1)`；S=0 时 PF=0。P 为负时代表反向有功。这不是无功/THD 计算器。

注意：指数平均不是电网整周期积分；窗口不跟随工频，结果会有二倍频纹波。后续 PFC 的 PF、THD 验收必须依赖独立的整周期或频谱测量。

## 过零检测 ZCD

`dpc_zcd_f32.h` 使用对称滞回：电压 `>+h` 确认为正，`<-h` 确认为负，区间内保持状态。只有负到正输出 `DPC_ZCD_RISING`、正到负输出 `DPC_ZCD_FALLING`；未知初始极性第一次确定时不报事件。它不提供去抖超时/频率估计。

## 验证与剩余路线

`M2_GRID` 配置打开这五种组件和 M1；Host/Zynq 双核/F28377S 有独立 defconfig。Python binary64 黄金向量为 SOGI 和功率递推各 96 点；另有 51 Hz 锁相、功率因数、滞回、非法参数及一百万拍长跑。详见 `docs/verification/m2_grid.md`。

完整 M2 仍需 PR、Notch、ATO、Boost PFC 与 PF/THD 闭环、SMO+I/f、霍尔 FOC、L1/L2 f64 全量与真实硬件周期/安全测量。
