# libnl-genl: generic netlink, used to talk to nl80211 (Wi-Fi stats).
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBNL REQUIRED IMPORTED_TARGET GLOBAL libnl-genl-3.0)

add_library(hylink_monitor STATIC link_state.cpp probe_window.cpp probe_link.cpp carrier.cpp wifi_stats.cpp)
target_include_directories(hylink_monitor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(hylink_monitor PUBLIC hylink_common PRIVATE PkgConfig::LIBNL)
