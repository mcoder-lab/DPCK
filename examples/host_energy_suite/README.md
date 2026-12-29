# 新能源与储能 L3 全拓扑闭环示例套件（`host_energy_suite`）

覆盖 DPCK L3 全部 **3 个新能源/储能应用模块**：

| 模块 | 演示工况 |
| :--- | :--- |
| **`APP_MPPT`** (`dpc_mppt_f32`) | 单二极管光伏阵列（Voc=400V, Pmpp≈3kW）P&O 与变步长 INC 寻优 + 功率限制回退 |
| **`APP_CHARGER`** (`dpc_charger_f32`) | 13 串锂电池组 `PRECHARGE -> CC -> CV -> FLOAT` 全段充电、温度补偿、热降额与 Ah/Wh 计量 |
| **`APP_BIDIR_DCDC`** (`dpc_bidir_dcdc_f32`) | `400V <-> 48V` 双向同步半桥 DC-DC，演示单连续占空比正负电流无缝过零换向 |

## 编译与运行

先按[快速开始](../../README.zh-CN.md#快速开始)完成主机库构建和安装，再从仓库根目录执行以下命令。

```bash
cmake -S examples/host_energy_suite -B build/ex_energy -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/ex_energy --parallel 4
./build/ex_energy/dpck_host_energy_suite
```
