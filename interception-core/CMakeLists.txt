add_library(interception-core STATIC
  src/flash_frequency_detector.cpp
  src/frame_downsampler.cpp
  src/luminance_delta.cpp
  src/interception_core.cpp
)

target_include_directories(interception-core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(APPLE)
  target_sources(interception-core PRIVATE
    src/pal_macos.mm
  )
  target_link_libraries(interception-core PUBLIC
    "-framework Cocoa"
    "-framework Metal"
    "-framework MetalKit"
    "-framework AVFoundation"
    "-framework CoreAudio"
  )
endif()
