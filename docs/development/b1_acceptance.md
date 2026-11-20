# B1 L0 基础可靠性开发与验收

> 当前批次：完整 B1（不拆分交付）；起点为已提交 B0 `7f2f2f3`；日期 2026-11-20。
> **“实现完成”和“D8 全项完成”是不同状态。** Host 软件测试不替代实板 WCET、TI/ARM 真机结果或人工审核。

## 开发范围和完成判据

- [x] 保持 L0 ABI（f32/f64、q15/q31、status 和 C28x CHAR_BIT）并增加定宽整数编译期检查。
- [x] 完善编译器抽象的普通内联和分支倾向宏；保留已有段/对齐/RESTRICT/断言约定。
- [x] 新增默认开启的 `SAFE_DENORMAL` Kconfig 和 CPU/CLA f32、CPU f64 清理原语；非有限值在 CPU 路径不会触发无效比较。
- [x] 约束平台/三角后端唯一性、denormal 开关和断言级别；维持现有平台/CLA 检查。
- [x] 通过独立黄金向量明确检验 sin 多项式/libm 的有限输入域、sqrt/rsqrt 大小动态范围；不更改实时 API 契约。
- [x] 完善版本查询与配置哈希区分，说明 CPU 屏障非同步原语。
- [x] 建立 Python L0 参考生成、黄金向量、Unity L0 单元测试及完整 24 配置矩阵。
- [x] 在 [L0 算法设计文档](../../algorithms/L0/core/foundations.md) 写明公式、输入域、异常、后端与安全边界。

## 可复现验证命令

```sh
python -B tools/dpck_tools/ref/L0/core/backend.py --check
python -B tools/ci/check_l0_matrix.py --generator "MinGW Makefiles"
python -B tools/ci/check_tree.py
python -B tools/ci/check_code_style.py --check
python -B tools/codegen/gen_precision.py --check
python -B tools/ci/check_development_plan.py
python -B -m unittest discover -s tools/ci -p "test_kconfig*.py"
python -B tools/ci/check_configs.py --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py --build --generator "MinGW Makefiles"
python -B tools/ci/check_export.py --compile --compiler gcc

cmake -S . -B build/host-b1 -G "MinGW Makefiles" \
  -DDPC_DEFCONFIG=host_m3_defconfig -DCMAKE_BUILD_TYPE=Debug \
  -DDPC_FLOAT_TRAPS=ON -DDPC_COVERAGE=ON
cmake --build build/host-b1 --parallel 4
ctest --test-dir build/host-b1 --output-on-failure --no-tests=error
python -B tools/ci/check_coverage.py build/host-b1
```

代码更改后所有验证需要重新运行；每条结论都应有完成时的日志。本项目不在 CI 中假设已经拥有所有交叉编译器。

## B1 验收证据

| 验证项 | 当前状态 | 备注 |
|---|---|---|
| 参考向量新生成/校验 | **通过** | Python `backend.py --check`；33 点正弦 f32/f64 黄金向量、开方动态范围向量，另有 4097 点 f32 三角密集扫描 |
| L0 完整配置矩阵 | **24/24 通过** | Host MinGW Debug + 浮点异常陷阱；libm/poly × denormal 开关 × f64 开关 × assert 0/1/2 |
| C99、C++ 公共头和严格警告 | **本机通过** | MinGW GCC 8.1，`-Werror` 等严格警告；各模块 C/C++ 头编译检查；**不代表 MSVC/ARM/TI 实际编译** |
| 原有 M0–M3 完整软件回归 | **48/48 通过** | MinGW Debug `DPC_FLOAT_TRAPS=ON` + `DPC_COVERAGE=ON`，含原有 14 项、33 模块烟测和新增 L0 |
| 33 个 L1/L2 模块独立构建与裁剪 | **33/33 通过** | 每模块独立配置、实际 Release 构建、链接及对应烟测；无 L3 累计激活 |
| Kconfig 配置随机矩阵 | **通过** | `check_configs.py --generator "MinGW Makefiles"`：所有 defconfig 往返、非法配置拒绝、allnoconfig、allyesconfig 和四组随机配置的实际构建/测试；隔离旧 CMake 缓存 |
| f32/f64 导出包消费端编译/链接 | **通过** | `check_export.py --compile --compiler gcc`；外部消费者仅用导出包内头/源码 |
| L0–L2 覆盖率 | **门槛通过** | `gcov` L0–L2 行 **811/826=98.18%**，分支 **690/764=90.31%**；D8 95%/90% |
| L3 软件兼容覆盖率 | **通过行门槛** | L3 行 **1304/1377=94.70%**；分支 **1329/1787=74.37%**，仍需进一步提升 |
| 规范/生成/文档核对 | **通过** | 源树检查、代码风格 224 文件、L1/L2 精度生成一致性、规划台账、Kconfig 单测及配置校验 |
| MSVC/Clang、ASan/UBSan、cppcheck/MISRA、clang-tidy、GCC analyzer | **本地未执行** | 本机无对应工具链，远端 GitHub Actions 配置已补检查但无本次运行记录；不得声称完成 D8 全工具链验收 |
| Zynq、F28377S CPU/CLA 真机及目标板 WCET | **待本版本实板取证** | 用户此前报告 M3 前已做上板测试，不等价于本次 B1 增量的真实硬件、周期数验证 |
| 人工代码评审 | **待人工评审** | 机器通过构建和测试不能替代 D8 人工评审 |

## 保留的责任边界

1. B1 **只提供**统一的状态清理原语；L1 滤波器等和 L2 观测器的每拍状态接入由 B3/B6 完成，不能以 B1 发布宣布旧模块已抗 denormal。
2. 库不在快速数学后端内部自动检查越界输入或 NaN。错误处理必须由调用边界和应用安全逻辑完成。
3. 软件屏障不是硬件隔离、互锁、Cache 维护、DMA 或 IPC 机制。
4. 未现场执行的交叉平台、WCET、MISRA/clang-tidy、人工评审必须保留“待验收”，不得自动打勾。
