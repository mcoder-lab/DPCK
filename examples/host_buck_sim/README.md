# Host 端到端示例：同步 Buck 闭环 + 触发录波 + FRA 扫频

本示例演示如何作为外部 CMake 工程通过 `find_package(dpck CONFIG REQUIRED)` 接入 DPCK，运行 48V → 12V 同步 Buck 闭环与 32 频点功率级 FRA 扫频，并用 `dpck_tools.debug` 生成交互式波形与 Bode 图。

## 构建与运行

```sh
# 1. 先安装 DPCK 到本地前缀（例如在仓库根目录执行）
cmake -S . -B build/host-install -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/host-install -j 4
cmake --install build/host-install --prefix build/dpck-install

# 2. 独立构建并运行本示例
cmake -S examples/host_buck_sim -B build/ex_buck -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/ex_buck
./build/ex_buck/dpck_host_buck_sim build/ex_buck

# 3. 使用上位机工具生成离线 HTML 波形与 Bode 图（并可自动综合 2P2Z 补偿器）
PYTHONPATH=tools python -m dpck_tools.debug scope build/ex_buck/buck_scope.dpck --ch-names Vout,IL,Duty --out-html build/ex_buck/buck_scope.html
PYTHONPATH=tools python -m dpck_tools.debug fra build/ex_buck/buck_fra.dpck --out-html build/ex_buck/buck_bode.html --out-json build/ex_buck/loop.json --design-type type2 --fs 100000 --fc 2000 --pm 55
```

## Check a loop design without a board

The scope trace comes from a current-mode controller. The separate FRA run measures the averaged
plant from duty to output voltage. The command above combines that plant with a proposed Type II
voltage controller offline. It does not apply those coefficients to the scope simulation.

Open `build/ex_buck/buck_bode.html`. The predicted gain crosses 0 dB three times. At 2 kHz it
crosses **upward**. The last falling crossing has about 11° of phase reserve. Adding one sample of
delay leaves about 2.5° there. These estimates only cover the sweep band.

Check the 32 measured points and all three crossings against a separate discrete model from the repository root.

```sh
python tools/ci/check_buck_fra.py build/ex_buck/buck_fra.dpck build/ex_buck/loop.json
```

Use `--response plant` for the plant alone and `--response loop` for measured loop gain.
See the [method, limits and alternative design](../../docs/verification/design_and_bindings.md#buck-fra).
