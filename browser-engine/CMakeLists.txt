add_library(browser-engine STATIC
  src/browser_engine.cpp
)

target_include_directories(browser-engine PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

set(SAFEVIEW_BROWSER_BACKEND "stub" CACHE STRING "Browser backend (stub|cef|webkit)")
target_compile_definitions(browser-engine PUBLIC
  SAFEVIEW_BROWSER_BACKEND=\"${SAFEVIEW_BROWSER_BACKEND}\"
)

if(SAFEVIEW_BROWSER_BACKEND STREQUAL "cef")
  if(NOT CEF_ROOT)
    file(GLOB _cef_candidates RELATIVE "${CMAKE_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/cef_binary_*")
    list(LENGTH _cef_candidates _cef_candidate_count)
    if(_cef_candidate_count EQUAL 1)
      list(GET _cef_candidates 0 _cef_candidate)
      set(CEF_ROOT "${CMAKE_SOURCE_DIR}/${_cef_candidate}" CACHE PATH "Path to CEF binary distribution root" FORCE)
    endif()
  endif()
  set(CEF_ROOT "${CEF_ROOT}" CACHE PATH "Path to CEF binary distribution root")
  set(CEF_FRAMEWORK "" CACHE PATH "Path to Chromium Embedded Framework.framework")
  if(NOT CEF_ROOT)
    message(FATAL_ERROR "SAFEVIEW_BROWSER_BACKEND=cef requires CEF_ROOT pointing at a CEF binary distribution.")
  endif()
  if(NOT CEF_FRAMEWORK)
    set(CEF_FRAMEWORK "${CEF_ROOT}/Release/Chromium Embedded Framework.framework" CACHE PATH "Path to Chromium Embedded Framework.framework" FORCE)
  endif()
  list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
  find_package(CEF REQUIRED)
  target_compile_definitions(browser-engine PRIVATE SAFEVIEW_USE_CEF=1)
  target_sources(browser-engine PRIVATE
    src/cef_offscreen.cpp
    src/cef_runtime.cpp
  )
  target_include_directories(browser-engine PRIVATE
    ${CEF_ROOT}
  )
  add_subdirectory(${CEF_ROOT}/libcef_dll libcef_dll_wrapper)
  target_link_libraries(browser-engine PRIVATE
    libcef_dll_wrapper
  )
  target_link_options(browser-engine PRIVATE
    "-F${CEF_ROOT}/Release"
    "-framework" "Chromium Embedded Framework"
  )
endif()
