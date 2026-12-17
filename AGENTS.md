## Integrating code into this project

- Treat existing project interfaces and data types as the source of truth.
- Adapt imported UI code to the project's backend contract.
- Extend the existing contract when required data or operations are missing.
  Update its implementations and callers together.
- Before adding an adapter, wrapper, or duplicate interface, inspect whether
  changing the existing code directly solves the requirement.
- Introduce an adapter only when an independently maintained dependency or
  compatibility requirement makes changing either interface impractical.
  Explain that requirement before implementation.
- Review the final change for duplicate types, forwarding-only classes,
  and conversions caused by abstractions introduced during the task.
