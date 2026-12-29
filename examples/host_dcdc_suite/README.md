# DC-DC 变换器 L3 全拓扑闭环示例套件（`host_dcdc_suite`）

覆盖 DPCK L3 全部 **7 个 DC-DC 拓扑模块**：

| 模块 | 演示工况 |
| :--- | :--- |
| **`APP_BUCK`** (`dpc_buck_f32`) | 48V -> 12V 同步 Buck + **6V 预偏置无冲击启动（v2.0.0）** |
| **`APP_BUCK_IL`** (`dpc_buck_il_f32`) | 3 相交错 Buck 均流 + 轻载切相（3 相 -> 1 相）+ 重载回切 |
| **`APP_FSBB`** (`dpc_fsbb_f32`) | 四开关升降压 48V(Buck) -> 24V(Buck-Boost) -> 16V(Boost) 全区无缝稳压 24V |
| **`APP_PSFB`** (`dpc_psfb_f32`) | 400V -> 48V 移相全桥闭环稳压 + 轻载 Burst 节能 |
| **`APP_DAB_SPS`** (`dpc_dab_sps_f32`) | 48V -> 44V 双有源桥单移相闭环稳压 |
| **`APP_DAB_EPS`** (`dpc_dab_eps_f32`) | 48V -> 44V 双有源桥扩展移相（原副边内外移相）闭环 |
| **`APP_LLC`** (`dpc_llc_f32`) | 400V -> 48V LLC 谐振变频（PFM）+ 轻载 Burst 闭环 |

## 编译与运行

先按[快速开始](../../README.zh-CN.md#快速开始)完成主机库构建和安装，再从仓库根目录执行以下命令。

```bash
cmake -S examples/host_dcdc_suite -B build/ex_dcdc -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/ex_dcdc --parallel 4
./build/ex_dcdc/dpck_host_dcdc_suite
```
