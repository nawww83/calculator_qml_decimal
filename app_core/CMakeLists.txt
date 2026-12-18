qt_add_executable(calculator
    AppCore.cpp
    controller.cpp
    main.cpp
    AppCore.h
    controller.h
    worker.h
)

target_link_libraries(calculator PRIVATE
    calculus
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

qt_add_resources(calculator "qml_resources"
    PREFIX "/"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES
        main.qml
        global_vars.js
)

if(WIN32)
    # Без WIN32_EXECUTABLE MinGW линкует exe с подсистемой CONSOLE,
    # и при запуске (в т.ч. через launch.cmd с `start`) появляется
    # лишнее консольное окно.
    set_target_properties(calculator PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(calculator PRIVATE app.rc)

    add_custom_command(TARGET calculator POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:calculus>"
            "$<TARGET_FILE_DIR:calculator>"
    )
endif()

if(UNIX AND NOT APPLE)
    set_target_properties(calculator PROPERTIES
        INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}"
    )
endif()

install(TARGETS calculator
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    BUNDLE DESTINATION "."
)
