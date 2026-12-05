add_executable(unit_tests unit_tests.cpp)

target_link_libraries(unit_tests PRIVATE arena_lib)

if(ENABLE_ASAN)
    if(MSVC)
        target_compile_options(unit_tests PRIVATE /fsanitize=address /Zi)
        target_link_options(unit_tests PRIVATE /INCREMENTAL:NO)
    else()
        target_compile_options(unit_tests PRIVATE -fsanitize=address -fno-omit-frame-pointer -g)
        target_link_options(unit_tests PRIVATE -fsanitize=address)
    endif()
endif()