# The process's log: stderr, the system's own log and the sinks the modules add. Its one mutable state is the process's,
# so it lives in platform, below core, which writes to it.
dwe_add_module(process_log
    LAYER core
    SOURCES
        src/ProcessLog.cpp)

if(ANDROID)
    target_sources(dwe_process_log PRIVATE src/sinks/android/LogcatSink.cpp)
    target_link_libraries(dwe_process_log PRIVATE log)
else()
    target_sources(dwe_process_log PRIVATE src/sinks/desktop/SystemLogSinks.cpp)
endif()
