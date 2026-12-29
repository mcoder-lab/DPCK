# 电机控制、伺服与参数辨识 L3 全模块闭环示例套件（`host_motor_suite`）

覆盖 DPCK L3 全部 **11 个电机/传感/伺服/辨识模块**：

| 模块 | 演示工况 |
| :--- | :--- |
| **`MOD_ENC_INC` + `MOD_FOC_CURRENT` + `APP_MC_FOC`** | 4 极对 PMSM 编码器有感双闭环 FOC 调速 |
| **`MOD_HALL` + `APP_MC_HALL`** | 三路 120° 霍尔有感 FOC + **静止超时后再起动重同步（v2.0.0）** |
| **`APP_MC_SMO`** | 无感滑模观测器 FOC：`ALIGN -> I/f -> 无扰切入 CLOSED` 全过程 |
| **`APP_MC_MTPA_FW`** | 凸极 IPMSM MTPA 磁阻转矩分配 + 高速电压外环弱磁扩速 |
| **`APP_MC_HFI`** | 高频脉振方波注入零速锁相与极性辨识 |
| **`APP_MC_SERVO`** | 工业三环位置伺服（S 曲线定位 + 速度/转矩模式无扰切换） |
| **`APP_MC_BLDC`** | 六步方波霍尔有感换相 + 速度/电流双环调速 |
| **`APP_MOTOR_ID`** | 离线 `Rs -> Ld -> Lq -> ψf` 最小二乘参数辨识 + 零极点对消 PI 自整定 |

## 编译与运行

先按[快速开始](../../README.zh-CN.md#快速开始)完成主机库构建和安装，再从仓库根目录执行以下命令。

```bash
cmake -S examples/host_motor_suite -B build/ex_motor -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/ex_motor --parallel 4
./build/ex_motor/dpck_host_motor_suite
```
