# ==================> Setup project
cmake_minimum_required(VERSION 3.20)
project("VSFM" LANGUAGES CXX)


# ==================> Set options
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)


# ==================> Add source code
set(SOURCES
  # Main
  src/main.cpp
  
  # Core
  src/core/filesystem.cpp
  src/core/merge_config.cpp
  src/core/merge_manager.cpp

  # UI
  src/ui/application.cpp
  src/ui/app_backend.cpp
  src/ui/filesystem_model.cpp
)


# ==================> Set include directories
set(INCLUDES
  
)


# ==================> Find Qt6 on the system
#set(CMAKE_PREFIX_PATH "C:/Qt/6.9.3/mingw_64/lib/cmake") # NOTE: Replace with your local path to Qt
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickControls2)


# ==================> Qt Policies
qt_policy(SET QTP0004 NEW)


# ==================> Create executable
add_executable(${PROJECT_NAME} ${SOURCES})


# ==================> Qt module
qt_add_qml_module(${PROJECT_NAME}
  URI vsfm
  VERSION 1.0
  RESOURCE_PREFIX /qt/qml
  QML_FILES
    src/ui/app_interface.qml  # Ensure the path to your QML file is correct
)


# ==================> Add dirs
target_include_directories(${PROJECT_NAME} PUBLIC
  ${INCLUDES}
)


# ==================> Add new define when building for release
target_compile_definitions(${PROJECT_NAME} PRIVATE
  $<$<CONFIG:Release>:APP_RELEASE_BUILD>
  $<$<NOT:$<CONFIG:Release>>:APP_DEV_BUILD>
  APP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)


# ==================> Link Qt
target_link_libraries(${PROJECT_NAME} PRIVATE
  Qt6::Core 
  Qt6::Gui 
  Qt6::Widgets 
  Qt6::Qml 
  Qt6::Quick
  Qt6::QuickControls2
)


# ==================> Hide the console window in release builds
# NOTE: Dev builds keep the console so println()/eprintln() output can be seen.
if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Release")
  set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE ON)
endif()


# ==================> Copy the config folder next to the executable after every build
# NOTE: The program reads "<exe folder>/config/config.json"
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/config"
    "$<TARGET_FILE_DIR:${PROJECT_NAME}>/config"
  COMMENT "Copying config folder next to the executable"
)


# ==================> Deploy target (Windows): 'cmake --build <build dir> --target deploy'
# Creates a standalone folder + zip containing the exe and everything it needs to run on another PC:
#   <build dir>/deploy/VSFM/      <- Ship this folder
#   <build dir>/deploy/VSFM.zip   <- Or this zip
if(WIN32)
  set(DEPLOY_DIR "${CMAKE_BINARY_DIR}/deploy")
  set(DEPLOY_APP_DIR "${DEPLOY_DIR}/${PROJECT_NAME}")

  # windeployqt lives in Qt's bin folder. (Qt6_DIR = <Qt>/lib/cmake/Qt6)
  find_program(WINDEPLOYQT_EXECUTABLE
    NAMES windeployqt6 windeployqt
    HINTS "${Qt6_DIR}/../../../bin"
  )

  # The compiler's own runtime DLLs. windeployqt copies the ones from Qt's install, which can be OLDER
  # than the compiler that built the exe (crashes with "entry point not found" on other PCs), so these are
  # copied over them afterwards.
  get_filename_component(COMPILER_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
  set(COMPILER_RUNTIME_DLLS)
  foreach(DLL libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
    if(EXISTS "${COMPILER_BIN_DIR}/${DLL}")
      list(APPEND COMPILER_RUNTIME_DLLS "${COMPILER_BIN_DIR}/${DLL}")
    endif()
  endforeach()

  if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    # Dev builds load the QML from the source folder, so they can't be shipped.
    add_custom_target(deploy
      COMMAND ${CMAKE_COMMAND} -E echo "Error: 'deploy' only works on a Release build. Use: cmake --preset release && cmake --build --preset release --target deploy"
      COMMAND ${CMAKE_COMMAND} -E false
    )
  elseif(NOT WINDEPLOYQT_EXECUTABLE)
    add_custom_target(deploy
      COMMAND ${CMAKE_COMMAND} -E echo "Error: Could not find windeployqt in '${Qt6_DIR}/../../../bin'."
      COMMAND ${CMAKE_COMMAND} -E false
    )
  else()
    add_custom_target(deploy
      # Start from an empty folder so old files never end up in the package
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${DEPLOY_DIR}"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${DEPLOY_APP_DIR}"

      # Executable + config
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:${PROJECT_NAME}>" "${DEPLOY_APP_DIR}"
      COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/config" "${DEPLOY_APP_DIR}/config"

      # Qt DLLs, plugins, and the QML modules imported by the UI (found by scanning --qmldir)
      COMMAND "${WINDEPLOYQT_EXECUTABLE}" --release --no-translations --no-system-d3d-compiler --no-opengl-sw
              --qmldir "${CMAKE_SOURCE_DIR}/src/ui" "${DEPLOY_APP_DIR}/$<TARGET_FILE_NAME:${PROJECT_NAME}>"

      # Compiler runtime DLLs (see note above)
      COMMAND ${CMAKE_COMMAND} -E copy ${COMPILER_RUNTIME_DLLS} "${DEPLOY_APP_DIR}"

      # Zip it up (chdir so the zip contains "VSFM/..." instead of the full path)
      COMMAND ${CMAKE_COMMAND} -E chdir "${DEPLOY_DIR}"
              ${CMAKE_COMMAND} -E tar cf "${PROJECT_NAME}.zip" --format=zip "${PROJECT_NAME}"

      DEPENDS ${PROJECT_NAME}
      COMMENT "Packaging ${PROJECT_NAME} into ${DEPLOY_DIR}"
      VERBATIM
    )
  endif()
endif()
