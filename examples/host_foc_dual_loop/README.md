# Host 端到端示例：PMSM FOC 双环 + L3 公共框架协同

本示例完整演示 `dpc_mc_foc_f32` 与 L3 公共框架四大组件（`dpc_fsm` 状态机、`dpc_ratediv` 10 分频错峰调度、`dpc_param_shadow` 无锁在线提速、`dpc_scope_f32` 触发录波）协同运行。

## 构建与运行

先按[快速开始](../../README.zh-CN.md#快速开始)完成主机库构建和安装，再从仓库根目录执行以下命令。

```sh
cmake -S examples/host_foc_dual_loop -B build/ex_foc -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/ex_foc
./build/ex_foc/dpck_host_foc_dual_loop build/ex_foc

PYTHONPATH=tools python -m dpck_tools.debug scope build/ex_foc/foc_scope.dpck --ch-names Speed_rad_s,Iq_A,Id_A --out-html build/ex_foc/foc_scope.html
```
