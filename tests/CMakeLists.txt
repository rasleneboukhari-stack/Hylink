find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(hylink_tests test_frame.cpp test_stream_stats.cpp test_link_state.cpp test_probe_window.cpp test_carrier.cpp test_wifi_stats.cpp test_controller.cpp test_duplicate_filter.cpp test_eth_socket.cpp test_config.cpp test_sensor_reader.cpp test_gpio_line.cpp)
target_link_libraries(hylink_tests PRIVATE hylink_common hylink_monitor hylink_controller hylink_redundancy hylink_config PkgConfig::LIBNL GTest::gtest_main)
gtest_discover_tests(hylink_tests)
target_compile_definitions(hylink_tests PRIVATE HYLINK_EXAMPLE_CONFIG="${PROJECT_SOURCE_DIR}/src/hylinkd/hylinkd.conf.example")
