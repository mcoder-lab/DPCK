# PFC 与逆变并网/构网 L3 全拓扑示例套件（`host_pfc_dcac_suite`）

覆盖 DPCK L3 全部 **6 个 PFC 与 DC-AC 拓扑模块**：

| 模块 | 演示工况 |
| :--- | :--- |
| **`APP_BOOST_PFC`** (`dpc_boost_pfc_f32`) | 220Vrms / 50Hz -> 400V 单相桥式 Boost PFC（含前馈外环抗饱和） |
| **`APP_TOTEM_PFC`** (`dpc_totem_pfc_f32`) | 无桥图腾柱 PFC（过零极性换向消隐 + 积分冻结） |
| **`APP_VIENNA_PFC`** (`dpc_vienna_pfc_f32`) | 三相三电平 Vienna 整流器（SRF-PLL + 700V 分裂母线中点平衡） |
| **`APP_GRID_TIE`** (`dpc_grid_tie_f32`) | 三相 LCL 并网逆变器（锁相并网 + LVRT 电压跌落无功优先穿越） |
| **`APP_INV_1PH`** (`dpc_inv_1ph_f32`) | 单相全桥逆变器（离网 PR 电压双环 + 并网 SOGI-PLL 电流环双模式） |
| **`APP_VSG_PCS`** (`dpc_vsg_pcs_f32`) | 三相构网型储能 PCS（虚拟同步机惯量与下垂构网输出） |

## 编译与运行

先按[快速开始](../../README.zh-CN.md#快速开始)完成主机库构建和安装，再从仓库根目录执行以下命令。

```bash
cmake -S examples/host_pfc_dcac_suite -B build/ex_pfc_dcac -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/ex_pfc_dcac --parallel 4
./build/ex_pfc_dcac/dpck_host_pfc_dcac_suite
```
