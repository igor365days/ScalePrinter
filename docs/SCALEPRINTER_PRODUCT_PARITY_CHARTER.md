# ScalePrinter product parity charter

## Purpose

Build a maximally faithful implementation of the legacy ScalePrinter v0.8
application inside the CT + ScalePrinter composition, following CT
architecture and engineering principles.

This is a migration of the existing application into CT, not a redesign,
feature-reduced edition, or simplified prototype.

## Source roles

- **ScalePrinter v0.8** is the functional and behavioral reference.
  It defines the operator-facing capabilities, workflows, protocol behavior,
  calculations, printer behavior, settings, and expected application UI.
- **CT** is the architectural and implementation reference.
  It defines component boundaries, ownership, hardware/service interfaces,
  lifecycle, reliability, and resource-management rules.

Where the legacy application contains a working behavior, preserve it unless
there is a documented technical reason to change it. Do not silently omit
features or reinterpret behavior during migration.

## Parity requirements

Preserve, as closely as possible:

- all operator capabilities and user scenarios;
- scale profiles, serial settings, protocols, framing, parsers, and request
  workflows;
- product and label-template management;
- template preview and associated file operations;
- product fields, label fields, calculations, barcode generation, and
  character encoding;
- printer transport and print workflows, including manual and automatic
  printing;
- application status, diagnostics, settings, and the operator interface;
- the functional behavior of the v0.8 application as a whole.

A module existing in the source tree or a successful compilation does not by
itself establish functional parity. Each capability must be mapped to its
legacy counterpart and verified by suitable tests or documented hardware
testing.

## CT implementation rules

- COMMON owns shared infrastructure and hardware/service access.
- ScalePrinter remains a separate APPLICATION and owns its application
  behavior and application data.
- Reuse CT/COMMON mechanisms; do not create parallel infrastructure or
  duplicate state, buffers, transports, or lifecycle management.
- Keep hardware access behind the established COMMON interfaces.
- Follow the project resource principles: justify and measure Flash, static
  RAM, heap and fragmentation, stack, CPU, background activity, network
  buffers, and storage writes.
- Prefer bounded buffers, event-driven work, and minimal allocations.
- Do not sacrifice required functionality or reliability merely to reduce
  code size or increase modularity.

## Operating assumptions and execution cadence

Assume normal continuous operation: power remains available and established
connections do not unexpectedly drop. Do not add power-loss recovery,
connection-recovery frameworks, retry orchestration, journals, or redundant
state solely for hypothetical interruptions. Keep ordinary input validation
and error reporting needed for correct operation.

Work in the largest coherent functional batches that can be implemented and
verified reasonably. Prefer completing an end-to-end capability over
splitting it into many tiny commits. Use focused native tests and the relevant
firmware builds; do not repeat broad audits of unchanged, already verified
components. Verification must remain sufficient to catch defects introduced
by the batch.

## Scope constraints

- BLE work is deferred until ScalePrinter functional parity is achieved and
  must not be introduced as part of this migration without an explicit
  decision.
- The standalone CT composition may retain its inert APPLICATION stub;
  the concrete ScalePrinter application is bound separately.
- Existing approved hardware mappings and storage contracts remain in force.
  In particular, ScalePrinter UART1 uses RX GPIO4 and TX GPIO3, and profile
  persistence uses the established A/B Storage mechanism.

## Completion criterion

ScalePrinter is considered migrated only when the v0.8 functional inventory
has been reconciled against the CT implementation, every required capability
is implemented, and each capability has an appropriate verification status.

The parity matrix must distinguish at least:

- **Implemented** — code exists in the CT + ScalePrinter architecture;
- **Verified** — behavior has passed an automated test or documented
  physical-device test;
- **Partial** — only part of the legacy behavior is present or verified;
- **Missing** — no equivalent implementation exists.

Do not report the application as complete based solely on successful builds,
the presence of modules, or a partial UI. Keep unresolved hardware-dependent
checks explicit.

## Working sequence

Use the engineering cycle:

1. inspect the legacy behavior and current CT implementation;
2. identify a bounded parity gap;
3. implement it using existing CT/COMMON contracts;
4. add or update tests;
5. run native tests and all relevant firmware builds;
6. inspect CI results and fix failures;
7. measure resource impact where applicable;
8. update the parity matrix and record what is implemented versus verified.

The priority is maximum functional parity and reliability with minimum
justified resource consumption.
