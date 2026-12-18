add_library(calculus SHARED
    calculus.cpp
    u128_utils.cpp
    calculus_global.h
    calculus.h
    cpu_topology.hpp
    decimal.h
    defines.h
    ecm_factorizer.hpp
    i128.hpp
    lfsr.h
    pollard.hpp
    rand_u128.h
    random_gen.h
    sign.hpp
    singular.hpp
    siqs.hpp
    u128.hpp
    u128_utils.h
    u128_utils.hpp
    ubig.hpp
    ulow.hpp
)

target_compile_definitions(calculus PRIVATE CALCULUS_LIBRARY)

target_include_directories(calculus PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(calculus PRIVATE -msse4.2 -fwrapv)
endif()

if(WIN32)
    set_target_properties(calculus PROPERTIES DEBUG_POSTFIX "d")
endif()

install(TARGETS calculus
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
