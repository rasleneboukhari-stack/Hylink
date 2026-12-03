add_library(hylink_config STATIC config.cpp)
target_include_directories(hylink_config PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(hylink_config PUBLIC hylink_common hylink_monitor hylink_controller hylink_redundancy)

add_executable(hylinkd main.cpp sender.cpp receiver.cpp)
target_link_libraries(hylinkd PRIVATE hylink_config)

install(TARGETS hylinkd RUNTIME DESTINATION bin)
