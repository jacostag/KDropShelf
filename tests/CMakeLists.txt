function(kdropshelf_add_test target source)
  add_executable(${target} ${source})
  target_link_libraries(${target} PRIVATE
    kdropshelf_core
    Qt6::Test
  )
  add_test(NAME ${target} COMMAND ${target})
  set_tests_properties(${target} PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
  )
endfunction()

kdropshelf_add_test(test_shelf_model test_shelf_model.cpp)
kdropshelf_add_test(test_shelf_controller test_shelf_controller.cpp)
kdropshelf_add_test(test_action_engine test_action_engine.cpp)
kdropshelf_add_test(test_update_checker test_update_checker.cpp)
kdropshelf_add_test(test_control_dbus test_control_dbus.cpp)
kdropshelf_add_test(test_thumbnail_and_tray test_thumbnail_and_tray.cpp)

add_executable(test_cli_and_dbus_ipc test_cli_and_dbus_ipc.cpp)
add_dependencies(test_cli_and_dbus_ipc kdropshelf)
target_link_libraries(test_cli_and_dbus_ipc PRIVATE
  kdropshelf_core
  Qt6::Test
)
target_compile_definitions(test_cli_and_dbus_ipc PRIVATE
  KDROPSHELF_BIN="$<TARGET_FILE:kdropshelf>"
)
find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session)
if(DBUS_RUN_SESSION_EXECUTABLE)
  add_test(NAME test_cli_and_dbus_ipc
    COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} -- $<TARGET_FILE:test_cli_and_dbus_ipc>
  )
  set_tests_properties(test_cli_and_dbus_ipc PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KDROPSHELF_PRIVATE_DBUS=1"
  )
else()
  add_test(NAME test_cli_and_dbus_ipc COMMAND test_cli_and_dbus_ipc)
  set_tests_properties(test_cli_and_dbus_ipc PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
  )
endif()

kdropshelf_add_test(test_qml_smoke test_qml_smoke.cpp)
set_tests_properties(test_qml_smoke PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
)
