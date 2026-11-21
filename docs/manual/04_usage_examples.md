# 4. C 语言编程实战与示例

DPCK 所有模块遵循完全一致的编程范式，学会一个模块即可举一反三使用全库。

---

## 4.1 统一的四步编程范式

每个带状态的模块都严格分为**配置结构体（`*_cfg_*_t`）**与**实例结构体（`*_t`）**：

1. **静态声明实例**：在全局静态区或任务结构体中声明实例（无需 `malloc`）。
2. **初始化并检查返回码**：停机阶段填写 `*_cfg_*_t`，调用 `*_init_*()`；必须检查返回值等于 `DPC_OK`（若参数含 `NaN`/越界，库会返回 `DPC_ERR_PARAM` 或 `DPC_ERR_RANGE` 并将实例清为安全零态）。
3. **启动前复位**：需要从指定初值无扰启动时调用 `*_reset_*()`（或 `*_track_*()`）。
4. **中断内确定性步进**：在定时中断/ADC EOC 中断中调用 `*_run_*()` 或 `*_fast_step_*()`，将返回的占空比/使能请求写入硬件 PWM 驱动。

> **线程安全约定**：同一算法实例在运行期只允许一个执行上下文写入（例如仅在 ADC 中断写）。如需在主循环动态修改快环参数，请使用 `dpc_param_shadow_t`（见示例 4）。

---

## 4.2 示例一：并联抗饱和 PI 控制器（20 kHz 电流环）

最基础的 L2 控制器调用模式（头文件：`L2/ctrl/controller/dpc_pi_f32.h`）：

```c
#include "L2/ctrl/controller/dpc_pi_f32.h"

static dpc_pi_f32_t g_i_pi;

int app_pi_setup(void)
{
    const dpc_pi_cfg_f32_t cfg = {
        .kp      = 0.8f,       /* 比例增益 [V/A] */
        .ki      = 120.0f,     /* 积分增益 [V/(A·s)] */
        .ts      = 50.0e-6f,   /* 控制周期 50 us (20 kHz) */
        .out_min = -24.0f,     /* 输出下限 [V] */
        .out_max = 24.0f,      /* 输出上限 [V] */
    };

    if (dpc_pi_init_f32(&g_i_pi, &cfg) != DPC_OK)
    {
        return -1;             /* 参数非法，禁止启动 PWM */
    }
    dpc_pi_reset_f32(&g_i_pi, 0.0f);
    return 0;
}

/* 在 20 kHz ADC 中断中调用（零循环、零除法、内联展开） */
float app_pi_isr(float i_ref, float i_meas)
{
    return dpc_pi_run_f32(&g_i_pi, i_ref - i_meas);
}
```

> **提示**：对于 2P2Z / 3P3Z 补偿器，还可以使用 `dpc_2p2z_run_immediate_f32()` 先算本拍输出立刻更新 PWM 寄存器，再调用 `dpc_2p2z_precompute_f32()` 预计算下一拍状态，大幅缩短 ADC 到 PWM 的采样-更新延迟。

---

## 4.3 示例二：同步 Buck 数字电源闭环（电压模式 / 2P2Z）

直接复用 L3 应用模块 `dpc_buck_f32`（内置软启动、输入欠/过压、输出过压、电感过流锁存保护）：

```c
#include "L3/app/power/dcdc/dpc_buck_f32.h"

static dpc_buck_f32_t g_buck;

int app_buck_setup(void)
{
    /* 2P2Z 系数可由 tools/dpck_tools/design 自动计算并直接粘贴（见 4.6 节） */
    dpc_buck_cfg_f32_t cfg = {0};
    cfg.mode         = DPC_BUCK_VOLTAGE_MODE;
    cfg.ts           = 10.0e-6f;     /* 100 kHz 快环 */
    cfg.slew         = 1200.0f;      /* 软启动斜率 1200 V/s (10 ms 升至 12 V) */
    cfg.v_in_min     = 36.0f;        /* 输入欠压保护 36 V */
    cfg.v_in_max     = 60.0f;        /* 输入过压保护 60 V */
    cfg.v_out_trip   = 15.0f;        /* 输出过压保护 15 V */
    cfg.current_trip = 10.0f;        /* 电感过流保护 10 A */

    cfg.voltage.b[0]    = 0.0412f;
    cfg.voltage.b[1]    = -0.0365f;
    cfg.voltage.b[2]    = -0.0021f;
    cfg.voltage.a[0]    = -1.2500f;
    cfg.voltage.a[1]    = 0.2500f;
    cfg.voltage.out_min = 0.0f;
    cfg.voltage.out_max = 0.90f;     /* 最大占空比 90% */

    return (dpc_buck_init_f32(&g_buck, &cfg) == DPC_OK) ? 0 : -1;
}

/* 100 kHz 快环中断 */
void app_buck_isr(float vin, float vout, float il, uint32_t run_cmd)
{
    const dpc_buck_in_f32_t in = {
        .vin          = vin,
        .vout         = vout,
        .il           = il,
        .reference    = 12.0f,       /* 目标输出 12.0 V */
        .sample_valid = 1u,
        .enable       = run_cmd,
    };
    dpc_buck_out_f32_t out;

    dpc_buck_fast_step_f32(&g_buck, &in, &out);

    if (out.pwm_enable != 0u)
    {
        /* BSP 驱动层：将归一化占空比 out.duty ∈ [0, 1] 写入硬件 PWM 比较器 */
        bsp_pwm_set_duty(out.duty);
        bsp_pwm_enable(1u);
    }
    else
    {
        /* 停机或触发软件故障锁存（可查看 out.faults 位掩码定位原因） */
        bsp_pwm_enable(0u);
    }
}
```

故障排除且 `run_cmd` 归零后，在后台调用 `dpc_buck_clear_f32(&g_buck)` 即可清除锁存故障恢复运行。

---

## 4.4 示例三：增量式编码器 PMSM FOC 双环控制

使用 `dpc_mc_foc_f32`（慢速环算转速与 `iq*`，快速环算 Clarke/Park、d/q 解耦 PI、电压圆限幅、SVPWM 与死区补偿）：

```c
#include "L3/app/motor/foc/dpc_mc_foc_f32.h"
#include "L3/app/common/dpc_ratediv.h"

static dpc_mc_foc_f32_t g_motor;
static dpc_ratediv_t    g_speed_div; /* 20 kHz 电流环 10 分频 -> 2 kHz 速度环 */

int app_motor_setup(void)
{
    dpc_mc_foc_cfg_f32_t cfg = {0};

    /* 1. 电流内环配置（20 kHz） */
    cfg.current.d = (dpc_pi_cfg_f32_t){ .kp = 2.0f, .ki = 400.0f, .ts = 50.0e-6f, .out_min = -24.0f, .out_max = 24.0f };
    cfg.current.q = cfg.current.d;
    cfg.current.ld            = 0.0012f;  /* d 轴电感 [H] */
    cfg.current.lq            = 0.0012f;  /* q 轴电感 [H] */
    cfg.current.flux          = 0.015f;   /* 永磁磁链 [Wb] */
    cfg.current.duty_guard    = 0.02f;    /* 最小占空比留边 2% */
    cfg.current.dead_fraction = 0.01f;    /* 死区占周期 1% */
    cfg.current.dead_band     = 0.15f;    /* 死区过零过渡电流半宽 [A] */

    /* 2. 速度外环配置（2 kHz） */
    cfg.speed = (dpc_pi_cfg_f32_t){ .kp = 0.08f, .ki = 1.5f, .ts = 500.0e-6f, .out_min = -8.0f, .out_max = 8.0f };

    /* 3. 编码器与保护门限 */
    cfg.encoder.counts_per_rev = 4096u;
    cfg.encoder.zero           = 0u;
    cfg.encoder.pole_pairs     = 4u;
    cfg.encoder.direction      = 1;
    cfg.speed_tau              = 0.005f;
    cfg.speed_limit            = 300.0f;  /* 最大机械转速 [rad/s] */
    cfg.current_trip           = 12.0f;   /* 相电流过流保护 [A] */
    cfg.bus_min                = 18.0f;
    cfg.bus_max                = 60.0f;

    const dpc_ratediv_cfg_t div_cfg = { .period = 10u, .phase = 0u };
    if (dpc_mc_foc_init_f32(&g_motor, &cfg) != DPC_OK) return -1;
    if (dpc_ratediv_init(&g_speed_div, &div_cfg) != DPC_OK) return -1;
    return 0;
}

/* 20 kHz ADC 中断入口 */
void app_motor_isr(dpc_abc_f32_t i_abc, float vdc, uint32_t enc_cnt, float spd_ref, uint32_t enable)
{
    if (dpc_ratediv_step(&g_speed_div) != 0u)
    {
        /* 每 10 拍运行一次 2 kHz 速度外环 */
        dpc_mc_foc_slow_step_f32(&g_motor, enc_cnt, spd_ref, enable);
    }

    const dpc_mc_foc_in_f32_t in = {
        .currents      = i_abc,
        .bus           = vdc,
        .encoder_count = enc_cnt,
        .sample_valid  = 1u,
        .enable        = enable,
    };
    dpc_mc_foc_out_f32_t out;
    dpc_mc_foc_fast_step_f32(&g_motor, &in, &out);

    if (out.pwm_enable != 0u)
    {
        bsp_pwm_set_3phase(out.control.duty.a, out.control.duty.b, out.control.duty.c);
        bsp_pwm_enable(1u);
    }
    else
    {
        bsp_pwm_enable(0u);
    }
}
```

---

## 4.5 示例四：在线无锁调参 + 实时触发录波（L3 公共框架）

在产品调试中，经常需要在不关中断的情况下通过串口/CAN 在线改写控制参数，并抓取瞬态波形排查超调。利用 `dpc_param_shadow` 与 `dpc_scope_f32` 可以几行代码完成：

```c
#include "L3/app/common/dpc_param_shadow.h"
#include "L3/app/common/dpc_scope_f32.h"
#include <string.h>

typedef struct { float kp; float ki; float vref; } tune_block_t;

static dpc_param_shadow_t g_shadow;
static dpc_scope_f32_t    g_scope;

void app_debug_init(void)
{
    tune_block_t init_p = { 0.8f, 120.0f, 12.0f };
    uint32_t words[3];
    memcpy(words, &init_p, sizeof(words));
    (void)dpc_param_shadow_init(&g_shadow, words, 3u);

    /* 配置 2 通道、256 点录波：通道 0 超过 11.5 V 上升沿触发，保留 64 点触发前波形 */
    const dpc_scope_cfg_f32_t sc = {
        .trigger_level   = 11.5f,
        .depth           = 256u,
        .pre_trigger     = 64u,
        .decimation      = 1u,
        .channel_count   = 2u,
        .trigger_channel = 0u,
        .trigger_mode    = DPC_SCOPE_TRIG_RISING,
        .reserved        = 0u,
    };
    (void)dpc_scope_init_f32(&g_scope, &sc);
    (void)dpc_scope_arm_f32(&g_scope);
}

/* 后台主循环：收到上位机调参指令后无锁发布（无需关中断） */
void app_bg_update_params(const tune_block_t *new_p)
{
    uint32_t words[3];
    memcpy(words, new_p, sizeof(words));
    (void)dpc_param_shadow_publish(&g_shadow, words);
}

/* 快环中断：O(1) 轮询新参数 + 推入录波采样 */
void app_fast_debug_hook(float vout, float il)
{
    uint32_t words[3];
    if (dpc_param_shadow_consume(&g_shadow, words) != 0u)
    {
        tune_block_t active;
        memcpy(&active, words, sizeof(active));
        /* 在快环安全点平滑应用 active.kp / active.ki / active.vref */
    }

    const dpc_f32_t samples[2] = { vout, il };
    (void)dpc_scope_push_f32(&g_scope, samples);
}
```

当 `g_scope.state == DPC_SCOPE_COMPLETE` 时，后台循环调用 `dpc_scope_read_f32(&g_scope, idx, ch, &val)` 按时间顺序读出 256 点完整波形发送给上位机，再调用 `dpc_scope_arm_f32(&g_scope)` 即可准备下一次抓取。

---

## 4.6 离线参数综合 + Python PC 闭环联合仿真工作流

在把参数烧录进板卡之前，推荐采用 **“离线算参 → PC 调 C 库闭环仿真 → 导出进 CCS/Vitis”** 的三步闭环流程：

```sh
# 第 1 步：用纯 Python K-factor 综合工具计算 2P2Z (Type II) 离散系数并直接输出 C 结构体
PYTHONPATH=tools python -m dpck_tools.design type2 \
  --fs 100000 --fc 2000 --pm 55 --gain-db -20 --phase-deg -140 --emit-c

# 第 2 步：运行内置的 Python ctypes 联合仿真测试（直接加载真实 C 源码编译的动态库运行 Buck 闭环与录波）
python -B -m unittest tools/ci/test_design_and_bindings.py -v
```

完整的命令行参数（支持 `pi`、`type2`、`type3`、`pr`、`notch`）及 Python `DpckLibrary` 绑定 API 说明，见下一章「**5. 离线补偿器设计与 Python 仿真**」。
