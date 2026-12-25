include_guard(GLOBAL)

# UndefinedBehaviorSanitizer as its own RelWithDebInfo-based config.
# AddressSanitizer already folds UBSan in on GCC/Clang; use this config when
# you want UB without ASan's memory overhead.

_my_project_register_sanitizer_config(UndefinedSanitizer)

if(WIN32)
    _my_project_sanitizer_uninstrumented(UndefinedSanitizer
        "Windows has no stable UBSan runtime for cl.exe/MinGW")
else()
    _my_project_add_sanitizer_flags(UndefinedSanitizer
        -fsanitize=undefined
        ${MY_PROJECT_UBSAN_EXTRA_FLAGS}
        -fno-omit-frame-pointer
        -fno-sanitize-recover=all
        -g)
    message(STATUS "sanitizers: UndefinedSanitizer instruments with UBSan")
endif()
