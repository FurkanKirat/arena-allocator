add_executable(unit_tests unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE arena_lib)
add_test(NAME unit_tests COMMAND unit_tests)

if(ENABLE_ASAN)
    add_executable(asan_neighbor_overflow asan_neighbor_overflow.cpp)
    target_link_libraries(asan_neighbor_overflow PRIVATE arena_lib)

    # Her iki hedefe de ASan flag'lerini tek döngüde uygula
    foreach(target unit_tests asan_neighbor_overflow)
        if(MSVC)
            target_compile_options(${target} PRIVATE /fsanitize=address /Zi)
            target_link_options(${target} PRIVATE /INCREMENTAL:NO)
        else()
            target_compile_options(${target} PRIVATE -fsanitize=address -fno-omit-frame-pointer -g)
            target_link_options(${target} PRIVATE -fsanitize=address)
        endif()
    endforeach()

    # CTest: ASan'ın "use-after-poison" hatası verip çökmesini BAŞARI say
    add_test(NAME asan_detects_neighbor_overflow COMMAND asan_neighbor_overflow)
    set_tests_properties(asan_detects_neighbor_overflow PROPERTIES
        PASS_REGULAR_EXPRESSION "AddressSanitizer: use-after-poison"
    )

    if(MSVC)
        get_filename_component(MSVC_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
        file(GLOB ASAN_DLLS "${MSVC_BIN_DIR}/clang_rt.asan_dynamic*.dll")
        if(ASAN_DLLS)
            add_custom_command(TARGET unit_tests POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ASAN_DLLS} $<TARGET_FILE_DIR:unit_tests>
            )
        endif()
    endif()
endif()