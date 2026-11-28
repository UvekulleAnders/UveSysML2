cmake_minimum_required(VERSION 3.24)
project(UveSysML2ModelTests LANGUAGES CXX)

include(CTest)

if(BUILD_TESTING)
	add_executable(SysMLModelTests
		SysMLModelTests.cpp
		../SysMLModel.cpp
		../ViewLayout.cpp
	)
	target_compile_features(SysMLModelTests PRIVATE cxx_std_20)
	target_compile_definitions(SysMLModelTests PRIVATE UNICODE _UNICODE UVESYSML2_MODEL_TESTS)
	target_include_directories(SysMLModelTests PRIVATE ..)
	target_link_libraries(SysMLModelTests PRIVATE windowsapp)
	add_test(NAME SysMLModelTests COMMAND SysMLModelTests)
endif()
