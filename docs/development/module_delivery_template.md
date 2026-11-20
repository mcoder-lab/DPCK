# 新模块交付模板（复制到对应镜像目录，不作为完成证据）

模块：`dpc_<name>_f32` · 批次：`B__-__` · 负责人：

## 算法设计文档 `docs/algorithms/Lx/<category>/<name>.md`

1. 目的与非目标；限制（不承担 BSP 硬件安全功能）
2. 数学定义与假设、连续域/离散域公式、离散化选择依据
3. 输入/输出范围、单位、数值边界、溢出/NaN/Inf/非正规数策略
4. 配置 `*_cfg_f32_t`、运行状态 `*_f32_t`、init/reset/run/set API 契约
5. 饱和/限幅/抗饱和、状态预置/动态参数切换规则、失败安全状态
6. 快速/慢速/后台调用上下文、时间复杂度上界、栈与 WCET 预算
7. 参数整定、误差分析、典型失效模式、局限、参考文献
8. 与现有模块/平台/精度的依赖和兼容性说明

## 镜像路径

- `include/Lx/<category>/dpc_<name>_f32.h`（公共中文 Doxygen）
- `src/Lx/<category>/dpc_<name>_f32.c`（如非纯内联）
- 生成的 `*_f64.h/.c`（仅 L1/L2 CPU 精度生成范围）
- `test/unit/Lx/<category>/test_dpc_<name>.c`
- `test/golden/Lx/<category>/dpc_<name>_vectors.h`
- `tools/dpck_tools/ref/Lx/<category>/<name>.py`
- `benchmark/cases/Lx/<category>/bench_dpc_<name>.c`
- `docs/algorithms/Lx/<category>/<name>.md`
- 所属 `src/Lx/.../Kconfig` 与模块独立主机测试

纯内联模块可省略空 .c。不得把黄金向量或 f64 生成结果当作手写主源。

## 必须准备的测试向量

- 初始化：有效、非法参数、边界范围、失败清零
- 执行：正常参考、饱和/解饱和、正负极限、长时间状态漂移
- 异常：NaN/Inf、下溢/溢出边界、定点饱和（如适用）
- 精度：Python 黄金向量、f32/f64 独立容差
- 工程：C99/C++ 头、编译零警告、单模块 Kconfig、随机组合、导出包
- 实时：无数据相关无界循环、性能/栈基准；目标板实测独立登记
- 回归：现有 M0–M3 对应路径不得退化

交付状态使用：未实现 / 部分实现 / 已实现未满足 D8 / 软件验收 / 目标板验收 / 完全验收。
