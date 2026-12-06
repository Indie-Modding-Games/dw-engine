# process_log

The process's log: one per process, like its stderr. It writes every line to stderr, to the system's own log (logcat
on Android) and to the sinks the modules add. It sits below `core`, whose `<CoreLog.hpp>` (`logInfo` and its
siblings) writes to it, so the only mutable state of the log is the process's (`core` layer, target
`dwe::process_log`).

## Public files

- `ProcessLog.hpp`: the levels, the sinks, `addProcessLogSink` and `writeProcessLog`

## Diagram

```mermaid
graph LR
  Modules -->|logInfo| CoreLog -->|writeProcessLog| ProcessLog
  ProcessLog --> stderr
  ProcessLog --> Logcat[system log]
  ProcessLog --> Sinks[added sinks]
```
