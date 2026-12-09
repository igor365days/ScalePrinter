# Project development principles

These rules govern implementation priorities for CT Modular / ScalePrinter.

## 1. Primary objective: reach a working result quickly

The highest priority is the **fastest practical delivery of a working prototype**, followed by the **fastest practical transition to a tested working unit**.

Work in this order:

1. Implement the minimum complete end-to-end functionality.
2. Build and run available automated tests.
3. Deliver the prototype for physical testing on the actual controller, scales and printer.
4. Fix issues found in real tests.
5. Stabilize the tested configuration and produce the working unit.

Prefer completing a usable vertical slice over polishing isolated subsystems or expanding speculative safeguards. Do not delay the prototype for nonessential abstractions, exhaustive edge-case coverage, or hypothetical scenarios.

## 2. Operating assumptions

Unless actual evidence indicates otherwise, assume:

- power is stable and uninterrupted;
- the controller runs continuously;
- the filesystem is healthy;
- network connections and software components operate normally.

Do not design or test elaborate power-loss recovery, rollback, backup, or restart-recovery mechanisms solely for hypothetical outages. Do not add redundant state machines or recovery layers without a demonstrated operational need.

## 3. Handle real errors, not imagined failure scenarios

Keep checks that protect normal operation and input/data correctness, including:

- malformed or unsupported input and files;
- invalid values and path names;
- buffer and size limits;
- insufficient storage space;
- actual filesystem read/write/rename failures;
- failed network or device operations when observed in normal operation.

These checks must remain proportionate to the feature. A real error must be handled clearly, but speculative recovery machinery is not a development goal.

## 4. Resource discipline

Every component must have a concrete purpose. Minimize Flash, static RAM, runtime heap, fragmentation, stack, temporary buffers, CPU load, background activity, network resources and storage writes.

Reuse existing COMMON mechanisms. Avoid unnecessary libraries, tasks, timers, polling, duplicate state, dynamic allocation and abstractions. Measure resource use for meaningful changes and retain enough margin for reliable operation.

Resource optimization must not become a reason to postpone the working prototype. First choose the simplest implementation that meets the actual requirements; optimize measured bottlenecks and meaningful resource costs.

## 5. Engineering workflow

For each bounded change:

1. Inspect the current implementation and reuse existing mechanisms.
2. Implement the smallest complete change.
3. Run relevant native tests and firmware builds.
4. Fix failures caused by the change.
5. Record what was actually verified.

Keep automated verification distinct from physical hardware verification. Never claim that hardware behavior is verified until it has been tested on the actual equipment.

## 6. Decision rule

Before adding functionality or defensive complexity, ask:

- Does it directly advance the working prototype or solve a demonstrated problem?
- Is there already a mechanism that can be reused?
- What is its measurable resource cost?
- Can the same requirement be met with a smaller implementation?
- Will it delay delivery without improving a tested requirement?

If it does not materially advance the prototype, solve a real problem, or protect a required behavior, defer it.

**Project priority: maximum practical functionality and reliability, delivered as quickly as possible, with the minimum justified complexity and resource consumption.**
