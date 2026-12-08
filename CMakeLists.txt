cmake_minimum_required(VERSION 3.21)
project(SmartLightDashboard VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Keep project files visible in Qt Creator.
set(SMARTLIGHT_PROJECT_FILES
  README.md
  config.ini
  config.example.ini
  database/schema.sql
  deploy/bullseye-backports.list
  deploy/mosquitto-smartlight.conf
  deploy/run-smartlight.sh
  qml/SmartLightPreview.qml
  src/DashboardBackend.cpp
  src/DashboardBackend.h
  src/prebuilt_launcher.cpp
  src/preview_main.cpp
  src/qml_main.cpp
)
add_custom_target(ProjectFiles SOURCES ${SMARTLIGHT_PROJECT_FILES})
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}"
  FILES ${SMARTLIGHT_PROJECT_FILES})

# The desktop cross kit ships newer Qt headers than the Qt 6.4 runtime on the
# Raspberry Pi.  A cross-linked QML executable can start and then terminate on
# the first button press with a missing Qt_6.5 symbol.  On cross builds deploy
# only the plain C++ launcher; it deliberately starts the ABI-compatible native
# dashboard built at /home/pi/smartlight/build on the Pi.
if(CMAKE_CROSSCOMPILING)
  add_executable(hello src/prebuilt_launcher.cpp)
  install(TARGETS hello RUNTIME DESTINATION bin)

  install(FILES config.ini
    DESTINATION bin
    RENAME smartlight-config.ini)
  install(FILES database/schema.sql
    DESTINATION bin
    RENAME smartlight-schema.sql)
  return()
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(MOSQUITTO QUIET IMPORTED_TARGET libmosquitto)

set(USE_BUNDLED_MOSQUITTO OFF)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
  set(BUNDLED_MOSQUITTO_ROOT
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mosquitto-arm64/usr")
  set(BUNDLED_MOSQUITTO_LIBDIR
    "${BUNDLED_MOSQUITTO_ROOT}/lib/aarch64-linux-gnu")
else()
  set(BUNDLED_MOSQUITTO_ROOT
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mosquitto/usr")
  set(BUNDLED_MOSQUITTO_LIBDIR
    "${BUNDLED_MOSQUITTO_ROOT}/lib/x86_64-linux-gnu")
endif()
if(NOT MOSQUITTO_FOUND
   AND EXISTS "${BUNDLED_MOSQUITTO_LIBDIR}/libmosquitto.so.1")
  add_library(PkgConfig::MOSQUITTO SHARED IMPORTED)
  set_target_properties(PkgConfig::MOSQUITTO PROPERTIES
    IMPORTED_LOCATION
      "${BUNDLED_MOSQUITTO_LIBDIR}/libmosquitto.so.1"
    INTERFACE_INCLUDE_DIRECTORIES
      "${BUNDLED_MOSQUITTO_ROOT}/include"
  )
  set(MOSQUITTO_FOUND ON)
  set(USE_BUNDLED_MOSQUITTO ON)
endif()

if(MOSQUITTO_FOUND)
  set(CMAKE_AUTOMOC ON)
  find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    Sql
  )
  if(COMMAND qt_policy)
    qt_policy(SET QTP0001 NEW)
  endif()

  qt_add_executable(smartlight-dashboard
    src/qml_main.cpp
    src/DashboardBackend.cpp
    src/DashboardBackend.h
  )

  qt_add_qml_module(smartlight-dashboard
    URI SmartLightDashboard
    VERSION 1.0
    RESOURCE_PREFIX "/"
    NO_CACHEGEN
    QML_FILES
      qml/SmartLightPreview.qml
  )

  target_link_libraries(smartlight-dashboard PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Sql
    PkgConfig::MOSQUITTO
  )

  add_executable(hello src/prebuilt_launcher.cpp)
  add_dependencies(hello smartlight-dashboard)

  if(USE_BUNDLED_MOSQUITTO)
    set_target_properties(smartlight-dashboard PROPERTIES
      BUILD_RPATH "${BUNDLED_MOSQUITTO_LIBDIR}"
      INSTALL_RPATH "$ORIGIN"
    )
    install(FILES
      "${BUNDLED_MOSQUITTO_LIBDIR}/libmosquitto.so.2.0.11"
      DESTINATION bin
      RENAME libmosquitto.so.1
    )
  endif()

  add_custom_command(TARGET hello POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/config.ini"
            "$<TARGET_FILE_DIR:hello>/smartlight-config.ini"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/database/schema.sql"
            "$<TARGET_FILE_DIR:hello>/smartlight-schema.sql"
  )
  install(TARGETS hello smartlight-dashboard RUNTIME DESTINATION bin)
else()
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
    message(STATUS
      "libmosquitto development files are missing; using the verified Pi binary")
    add_executable(hello src/prebuilt_launcher.cpp)
    install(TARGETS hello RUNTIME DESTINATION bin)
    install(PROGRAMS prebuilt/hello
      DESTINATION bin
      RENAME smartlight-dashboard
    )
  else()
    message(STATUS
      "libmosquitto development files are missing; building the desktop UI preview")
    find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)
    set(CMAKE_AUTOMOC ON)
    if(COMMAND qt_policy)
      qt_policy(SET QTP0001 NEW)
    endif()

    qt_add_executable(hello src/preview_main.cpp)
    qt_add_qml_module(hello
      URI SmartLightDashboard
      VERSION 1.0
      RESOURCE_PREFIX "/"
      NO_CACHEGEN
      QML_FILES qml/SmartLightPreview.qml
    )
    target_link_libraries(hello PRIVATE
      Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick
    )
    install(TARGETS hello RUNTIME DESTINATION bin)
  endif()
endif()
install(FILES config.ini
  DESTINATION bin
  RENAME smartlight-config.ini
)
install(FILES database/schema.sql
  DESTINATION bin
  RENAME smartlight-schema.sql
)
