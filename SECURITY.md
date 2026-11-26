# Security & Safety Policy

## Supported Versions

| Version | Supported |
|---|---|
| `2.0.x` | Yes |
| `< 2.0.0` | Upgrade to latest `2.0.x` |

## Reporting a Vulnerability or Safety-Critical Numerical Defect

If you discover a numerical defect (e.g., unhandled overflow, NaN/Inf propagation, memory corruption, or fault-latch bypass) or a security issue in the Python tooling / exporters, please report it privately before opening a public issue:

- **GitHub Security Advisories**: Use the repository's **Security → Advisories → Report a vulnerability** workflow on GitHub (`https://github.com/mcoder-lab/DPCK/security/advisories`).
- Please include the affected module/file, DPCK version or commit SHA, target platform/compiler, and a minimal reproduction test case.

We aim to acknowledge reports within 3 business days and provide a fix or mitigation plan promptly.

## Hardware & Electrical Safety Boundary

**DPCK** is a software-only control algorithm library. It calculates control outputs and software-level `pwm_enable` / fault flags only and **never replaces hardware protection circuitry**.

Before energizing any high-voltage power stage or rotating machine:

1. Implement independent hardware over-current / over-voltage comparators (e.g., C2000 Trip Zone, FPGA hardware interlock) and gate-driver hardware dead-time / shoot-through prevention.
2. Perform formal Worst-Case Execution Time (WCET) analysis, hardware-in-the-loop (HIL) validation, and applicable electrical/grid compliance certification for your final product.
