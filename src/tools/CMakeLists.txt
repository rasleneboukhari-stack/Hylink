add_executable(hylink-talker talker.cpp)
target_link_libraries(hylink-talker PRIVATE hylink_common)
add_executable(hylink-listener listener.cpp)
target_link_libraries(hylink-listener PRIVATE hylink_common)
add_executable(hylink-wifi wifi.cpp)
target_link_libraries(hylink-wifi PRIVATE hylink_monitor)

install(TARGETS hylink-talker hylink-listener hylink-wifi RUNTIME DESTINATION bin)
