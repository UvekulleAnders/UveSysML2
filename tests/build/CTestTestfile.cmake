# CMake generated Testfile for 
# Source directory: C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests
# Build directory: C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
if(CTEST_CONFIGURATION_TYPE MATCHES "^([Dd][Ee][Bb][Uu][Gg])$")
  add_test([=[SysMLModelTests]=] "C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/build/Debug/SysMLModelTests.exe")
  set_tests_properties([=[SysMLModelTests]=] PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/CMakeLists.txt;14;add_test;C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
  add_test([=[SysMLModelTests]=] "C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/build/Release/SysMLModelTests.exe")
  set_tests_properties([=[SysMLModelTests]=] PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/CMakeLists.txt;14;add_test;C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Mm][Ii][Nn][Ss][Ii][Zz][Ee][Rr][Ee][Ll])$")
  add_test([=[SysMLModelTests]=] "C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/build/MinSizeRel/SysMLModelTests.exe")
  set_tests_properties([=[SysMLModelTests]=] PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/CMakeLists.txt;14;add_test;C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/CMakeLists.txt;0;")
elseif(CTEST_CONFIGURATION_TYPE MATCHES "^([Rr][Ee][Ll][Ww][Ii][Tt][Hh][Dd][Ee][Bb][Ii][Nn][Ff][Oo])$")
  add_test([=[SysMLModelTests]=] "C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/build/RelWithDebInfo/SysMLModelTests.exe")
  set_tests_properties([=[SysMLModelTests]=] PROPERTIES  _BACKTRACE_TRIPLES "C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/CMakeLists.txt;14;add_test;C:/Users/Anders Sandberg/source/repos/UvekulleAnders/UveSysML2/UveSysML2/tests/CMakeLists.txt;0;")
else()
  add_test([=[SysMLModelTests]=] NOT_AVAILABLE)
endif()
