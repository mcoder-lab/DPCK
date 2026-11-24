/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_compiler.h
 *  @brief 编译器语法与存放段抽象。硬件选择由 Kconfig 决定。
 */
#ifndef DPC_COMPILER_H
#define DPC_COMPILER_H

#include "L0/core/dpc_config.h"

#define DPC_STATIC_INLINE static inline
/* C99 普通内联仅提供关键字；对外热点入口应选 static/force 形式。 */
#define DPC_INLINE inline

/* 分支倾向仅提示编译器，不改变条件求值次数或正常控制流。 */
#if defined(__GNUC__) || defined(__clang__)
#define DPC_LIKELY(condition) (__builtin_expect(!!(condition), 1))
#define DPC_UNLIKELY(condition) (__builtin_expect(!!(condition), 0))
#else
#define DPC_LIKELY(condition) (!!(condition))
#define DPC_UNLIKELY(condition) (!!(condition))
#endif


/* MISRA 偏离 DEV-04：段属性和强制内联需要编译器扩展。 */
#if defined(__TI_COMPILER_VERSION__) || defined(__GNUC__) || defined(__clang__)
#if defined(DPC_COVERAGE_BUILD)
/* 覆盖率使用单个函数体，避免同一个内联函数在多个调用点重复计入分支。 */
#define DPC_FORCE_INLINE static __attribute__((noinline, unused))
#else
#define DPC_FORCE_INLINE static inline __attribute__((always_inline))
#endif
#define DPC_SECTION(name) __attribute__((section(name)))
#define DPC_ALIGN(n) __attribute__((aligned(n)))
#define DPC_RESTRICT __restrict
#elif defined(__ICCARM__)
#define DPC_FORCE_INLINE static inline
#define DPC_SECTION(name) __attribute__((section(name)))
#define DPC_ALIGN(n) __attribute__((aligned(n)))
#define DPC_RESTRICT restrict
#elif defined(_MSC_VER)
#define DPC_FORCE_INLINE static __forceinline
#define DPC_SECTION(name)
#define DPC_ALIGN(n) __declspec(align(n))
#define DPC_RESTRICT __restrict
#else
#error "Unsupported DPCK compiler"
#endif

#if DPC_CFG_SECT_RAMFUNC_ENABLE && !DPC_TARGET_CLA
#define DPC_RAMFUNC DPC_SECTION(DPC_CFG_SECT_RAMFUNC_NAME)
#else
#define DPC_RAMFUNC
#endif

#if DPC_CFG_SECT_FASTDATA_ENABLE
#define DPC_FASTDATA DPC_SECTION(DPC_CFG_SECT_FASTDATA_NAME)
#else
#define DPC_FASTDATA
#endif

#define DPC_UNUSED(value) ((void)(value))

#if defined(__cplusplus)
#define DPC_STATIC_ASSERT(condition, name) static_assert((condition), #name)
#else
/* MISRA 偏离 DEV-03：C99 使用唯一的类型名提供编译期检查。 */
#define DPC_STATIC_ASSERT(condition, name) typedef char name[(condition) ? 1 : -1]
#endif

#endif
