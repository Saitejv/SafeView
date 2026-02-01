set(SAFEVIEW_APP_NAME "SafeView")
set(SAFEVIEW_APP_BUNDLE_ID "com.safeview.interposer")
set(SAFEVIEW_VERSION_SHORT "0.1.0")
set(SAFEVIEW_APP_EXECUTABLE "safeview-app")
set(SAFEVIEW_APP_INFO_PLIST_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/resources/app-Info.plist.in")
set(SAFEVIEW_APP_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/app-Info.plist")
configure_file("${SAFEVIEW_APP_INFO_PLIST_TEMPLATE}" "${SAFEVIEW_APP_INFO_PLIST}" @ONLY)

add_executable(safeview-app MACOSX_BUNDLE
  src/main.mm
)

target_link_libraries(safeview-app PRIVATE
  interception-core
  browser-engine
  "-framework Cocoa"
  "-framework Metal"
  "-framework MetalKit"
  "-framework MetalPerformanceShaders"
  "-framework AVFoundation"
  "-framework CoreAudio"
  "-framework IOSurface"
  "-framework QuartzCore"
)

if(SAFEVIEW_BROWSER_BACKEND STREQUAL "cef")
  target_compile_definitions(safeview-app PRIVATE SAFEVIEW_USE_CEF=1)
  if(NOT CEF_FRAMEWORK)
    message(FATAL_ERROR "CEF_FRAMEWORK must be set when SAFEVIEW_BROWSER_BACKEND=cef.")
  endif()
  target_link_libraries(safeview-app PRIVATE libcef_dll_wrapper)
  target_include_directories(safeview-app PRIVATE
    ${CEF_ROOT}
  )
  target_link_options(safeview-app PRIVATE
    "-F${CEF_ROOT}/Release"
    "-framework" "Chromium Embedded Framework"
  )
  add_custom_command(TARGET safeview-app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:safeview-app>/Contents/Frameworks"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CEF_FRAMEWORK}"
            "$<TARGET_BUNDLE_DIR:safeview-app>/Contents/Frameworks/Chromium Embedded Framework.framework"
  )

  if(APPLE)
    set(SAFEVIEW_HELPER_APP_SUFFIXES
      "::"
      " (Alerts):_alerts:.alerts"
      " (GPU):_gpu:.gpu"
      " (Plugin):_plugin:.plugin"
      " (Renderer):_renderer:.renderer"
    )
    set(SAFEVIEW_HELPER_TARGET "safeview-app_Helper")
    set(SAFEVIEW_HELPER_OUTPUT_NAME "SafeView Helper")
    set(SAFEVIEW_HELPER_INFO_PLIST_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/resources/helper-Info.plist.in")
    set(SAFEVIEW_APP_BUNDLE "$<TARGET_BUNDLE_DIR:safeview-app>")

    foreach(_suffix_list ${SAFEVIEW_HELPER_APP_SUFFIXES})
      string(REPLACE ":" ";" _suffix_list ${_suffix_list})
      list(GET _suffix_list 0 _name_suffix)
      list(GET _suffix_list 1 _target_suffix)
      list(GET _suffix_list 2 _plist_suffix)

      set(_helper_target "${SAFEVIEW_HELPER_TARGET}${_target_suffix}")
      set(_helper_output_name "${SAFEVIEW_HELPER_OUTPUT_NAME}${_name_suffix}")

      set(_helper_info_plist "${CMAKE_CURRENT_BINARY_DIR}/helper-Info${_target_suffix}.plist")
      file(READ "${SAFEVIEW_HELPER_INFO_PLIST_TEMPLATE}" _plist_contents)
      string(REPLACE "\${EXECUTABLE_NAME}" "${_helper_output_name}" _plist_contents "${_plist_contents}")
      string(REPLACE "\${PRODUCT_NAME}" "${_helper_output_name}" _plist_contents "${_plist_contents}")
      string(REPLACE "\${BUNDLE_ID_SUFFIX}" "${_plist_suffix}" _plist_contents "${_plist_contents}")
      string(REPLACE "\${VERSION_SHORT}" "${SAFEVIEW_VERSION_SHORT}" _plist_contents "${_plist_contents}")
      file(WRITE "${_helper_info_plist}" "${_plist_contents}")

      add_executable(${_helper_target} MACOSX_BUNDLE
        src/cef_process_helper_mac.cc
      )
      target_include_directories(${_helper_target} PRIVATE
        ${CEF_ROOT}
      )
      target_link_libraries(${_helper_target} PRIVATE libcef_dll_wrapper)
      target_link_options(${_helper_target} PRIVATE
        "-F${CEF_ROOT}/Release"
        "-framework" "Chromium Embedded Framework"
      )
      set_target_properties(${_helper_target} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${_helper_info_plist}"
        OUTPUT_NAME "${_helper_output_name}"
      )

      add_dependencies(safeview-app "${_helper_target}")

      add_custom_command(
        TARGET safeview-app
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_BINARY_DIR}/${_helper_output_name}.app"
                "${SAFEVIEW_APP_BUNDLE}/Contents/Frameworks/${_helper_output_name}.app"
        COMMAND ${CMAKE_COMMAND} -E make_directory
                "${SAFEVIEW_APP_BUNDLE}/Contents/Frameworks/${_helper_output_name}.app/Contents/Frameworks"
        COMMAND ${CMAKE_COMMAND} -E rm -rf
                "${SAFEVIEW_APP_BUNDLE}/Contents/Frameworks/${_helper_output_name}.app/Contents/Frameworks/Chromium Embedded Framework.framework"
        COMMAND ${CMAKE_COMMAND} -E create_symlink
                "${SAFEVIEW_APP_BUNDLE}/Contents/Frameworks/Chromium Embedded Framework.framework"
                "${SAFEVIEW_APP_BUNDLE}/Contents/Frameworks/${_helper_output_name}.app/Contents/Frameworks/Chromium Embedded Framework.framework"
        VERBATIM
      )
    endforeach()
  endif()
endif()

set_target_properties(safeview-app PROPERTIES
  OUTPUT_NAME "${SAFEVIEW_APP_EXECUTABLE}"
  MACOSX_BUNDLE_BUNDLE_NAME "${SAFEVIEW_APP_NAME}"
  MACOSX_BUNDLE_GUI_IDENTIFIER "${SAFEVIEW_APP_BUNDLE_ID}"
  MACOSX_BUNDLE_BUNDLE_VERSION "${SAFEVIEW_VERSION_SHORT}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${SAFEVIEW_VERSION_SHORT}"
  MACOSX_BUNDLE_INFO_PLIST "${SAFEVIEW_APP_INFO_PLIST}"
)
