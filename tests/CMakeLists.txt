add_executable(safeview-test-versions
  test_versions.cpp
)

target_link_libraries(safeview-test-versions PRIVATE
  interception-core
  browser-engine
)

target_include_directories(safeview-test-versions PRIVATE
  ${CMAKE_SOURCE_DIR}/interception-core/include
  ${CMAKE_SOURCE_DIR}/browser-engine/include
)

if(SAFEVIEW_BROWSER_BACKEND STREQUAL "cef")
  if(NOT CEF_FRAMEWORK)
    message(FATAL_ERROR "CEF_FRAMEWORK must be set when SAFEVIEW_BROWSER_BACKEND=cef.")
  endif()
  target_link_libraries(safeview-test-versions PRIVATE libcef_dll_wrapper)
  target_link_options(safeview-test-versions PRIVATE
    "-F${CEF_ROOT}/Release"
    "-framework" "Chromium Embedded Framework"
  )
endif()

add_executable(safeview-test-pal
  test_pal.cpp
)

target_link_libraries(safeview-test-pal PRIVATE
  interception-core
)

target_include_directories(safeview-test-pal PRIVATE
  ${CMAKE_SOURCE_DIR}/interception-core/include
)

add_test(NAME safeview.test_versions COMMAND safeview-test-versions)
add_test(NAME safeview.test_pal COMMAND safeview-test-pal)

if(SAFEVIEW_BROWSER_BACKEND STREQUAL "cef")
  set_tests_properties(safeview.test_versions PROPERTIES DISABLED TRUE)
endif()

add_executable(safeview-test-ring-buffers
  test_ring_buffers.cpp
)

target_include_directories(safeview-test-ring-buffers PRIVATE
  ${CMAKE_SOURCE_DIR}/interception-core/include
)

add_test(NAME safeview.test_ring_buffers COMMAND safeview-test-ring-buffers)

add_executable(safeview-test-av-sync
  test_av_sync.cpp
)

target_include_directories(safeview-test-av-sync PRIVATE
  ${CMAKE_SOURCE_DIR}/interception-core/include
)

add_test(NAME safeview.test_av_sync COMMAND safeview-test-av-sync)

add_executable(safeview-test-av-pipeline
  test_av_pipeline.cpp
)

target_include_directories(safeview-test-av-pipeline PRIVATE
  ${CMAKE_SOURCE_DIR}/interception-core/include
)

add_test(NAME safeview.test_av_pipeline COMMAND safeview-test-av-pipeline)

add_executable(safeview-test-frame-downsample
  test_frame_downsample.cpp
)

target_link_libraries(safeview-test-frame-downsample PRIVATE
  interception-core
)

target_include_directories(safeview-test-frame-downsample PRIVATE
  ${CMAKE_SOURCE_DIR}/interception-core/include
)

add_test(NAME safeview.test_frame_downsample COMMAND safeview-test-frame-downsample)

add_executable(safeview-test-luminance-delta
  test_luminance_delta.cpp
)

target_link_libraries(safeview-test-luminance-delta PRIVATE
  interception-core
)

target_include_directories(safeview-test-luminance-delta PRIVATE
  ${CMAKE_SOURCE_DIR}/interception-core/include
)

add_test(NAME safeview.test_luminance_delta COMMAND safeview-test-luminance-delta)

add_executable(safeview-test-flash-frequency
  test_flash_frequency.cpp
)

target_link_libraries(safeview-test-flash-frequency PRIVATE
  interception-core
)

target_include_directories(safeview-test-flash-frequency PRIVATE
  ${CMAKE_SOURCE_DIR}/interception-core/include
)

add_test(NAME safeview.test_flash_frequency COMMAND safeview-test-flash-frequency)

if(SAFEVIEW_BROWSER_BACKEND STREQUAL "cef")
  add_executable(safeview-test-cef-offscreen
    test_cef_offscreen_smoke.cpp
  )

  target_link_libraries(safeview-test-cef-offscreen PRIVATE
    browser-engine
    libcef_dll_wrapper
    "-framework CoreFoundation"
  )

  target_include_directories(safeview-test-cef-offscreen PRIVATE
    ${CMAKE_SOURCE_DIR}/browser-engine/include
  )

  target_link_options(safeview-test-cef-offscreen PRIVATE
    "-F${CEF_ROOT}/Release"
    "-framework" "Chromium Embedded Framework"
  )

  if(TARGET safeview-app)
    add_dependencies(safeview-test-cef-offscreen safeview-app)
  endif()

  add_custom_command(TARGET safeview-test-cef-offscreen POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/Frameworks"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CEF_FRAMEWORK}"
            "${CMAKE_BINARY_DIR}/Frameworks/Chromium Embedded Framework.framework"
  )

  add_test(NAME safeview.test_cef_offscreen COMMAND safeview-test-cef-offscreen)
  set_tests_properties(safeview.test_cef_offscreen PROPERTIES
    ENVIRONMENT
      "CEF_ROOT=${CEF_ROOT};SAFEVIEW_HELPER_PATH=${CMAKE_BINARY_DIR}/safeview-app/safeview-app.app/Contents/Frameworks/SafeView Helper.app/Contents/MacOS/SafeView Helper;TMPDIR=/tmp;SAFEVIEW_SINGLE_PROCESS=1"
    SKIP_RETURN_CODE 125
  )
endif()
