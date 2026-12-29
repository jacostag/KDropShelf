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
kdropshelf_add_test(test_qml_smoke test_qml_smoke.cpp)
set_tests_properties(test_qml_smoke PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
)
