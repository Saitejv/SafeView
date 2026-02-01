# CMake generated Testfile for 
# Source directory: /Users/saitejvelaga/Documents/projects/SafeView/tests
# Build directory: /Users/saitejvelaga/Documents/projects/SafeView/build/tests
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test([=[safeview.test_versions]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-versions")
set_tests_properties([=[safeview.test_versions]=] PROPERTIES  DISABLED "TRUE" _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;38;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
add_test([=[safeview.test_pal]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-pal")
set_tests_properties([=[safeview.test_pal]=] PROPERTIES  _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;39;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
add_test([=[safeview.test_ring_buffers]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-ring-buffers")
set_tests_properties([=[safeview.test_ring_buffers]=] PROPERTIES  _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;53;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
add_test([=[safeview.test_av_sync]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-av-sync")
set_tests_properties([=[safeview.test_av_sync]=] PROPERTIES  _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;63;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
add_test([=[safeview.test_av_pipeline]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-av-pipeline")
set_tests_properties([=[safeview.test_av_pipeline]=] PROPERTIES  _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;73;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
add_test([=[safeview.test_frame_downsample]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-frame-downsample")
set_tests_properties([=[safeview.test_frame_downsample]=] PROPERTIES  _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;87;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
add_test([=[safeview.test_luminance_delta]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-luminance-delta")
set_tests_properties([=[safeview.test_luminance_delta]=] PROPERTIES  _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;101;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
add_test([=[safeview.test_flash_frequency]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-flash-frequency")
set_tests_properties([=[safeview.test_flash_frequency]=] PROPERTIES  _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;115;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
add_test([=[safeview.test_cef_offscreen]=] "/Users/saitejvelaga/Documents/projects/SafeView/build/tests/safeview-test-cef-offscreen")
set_tests_properties([=[safeview.test_cef_offscreen]=] PROPERTIES  ENVIRONMENT "CEF_ROOT=/Users/saitejvelaga/Documents/projects/SafeView/cef_binary_144.0.12+g1a1008c+chromium-144.0.7559.110_macosarm64;SAFEVIEW_HELPER_PATH=/Users/saitejvelaga/Documents/projects/SafeView/build/safeview-app/safeview-app.app/Contents/Frameworks/SafeView Helper.app/Contents/MacOS/SafeView Helper;TMPDIR=/tmp;SAFEVIEW_SINGLE_PROCESS=1" SKIP_RETURN_CODE "125" _BACKTRACE_TRIPLES "/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;148;add_test;/Users/saitejvelaga/Documents/projects/SafeView/tests/CMakeLists.txt;0;")
