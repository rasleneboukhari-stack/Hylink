add_library(hylink_common STATIC frame.cpp stream_stats.cpp config_file.cpp log.cpp eth_socket.cpp sequence_window.cpp sensor_reader.cpp gpio_line.cpp)
target_include_directories(hylink_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
find_package(Threads REQUIRED)  # sensor_reader
target_link_libraries(hylink_common PUBLIC Threads::Threads)
