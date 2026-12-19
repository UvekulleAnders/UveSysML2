cmake_minimum_required(VERSION 3.24)
project(UveSysML2ModelTests LANGUAGES CXX)

include(CTest)

if(BUILD_TESTING)
	add_library(Viewpoints STATIC ../ViewpointRules.cpp)
	target_compile_features(Viewpoints PUBLIC cxx_std_17)
	target_include_directories(Viewpoints PUBLIC ..)

	add_library(SysMLCore STATIC ../SysMLModel.cpp)
	target_compile_features(SysMLCore PUBLIC cxx_std_17)
	target_include_directories(SysMLCore PUBLIC ..)
	target_link_libraries(SysMLCore PUBLIC Viewpoints)

	add_executable(SysMLModelTests
		SysMLModelTests.cpp
		../SysMLWindowsServices.cpp
		../ModelEditCommands.cpp
		../ViewLayout.cpp
		../RecentProjects.cpp
		../ProjectWorkspace.cpp
	)
	target_compile_features(SysMLModelTests PRIVATE cxx_std_20)
	get_filename_component(UVESYSML2_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
	file(TO_CMAKE_PATH "${UVESYSML2_REPO_ROOT}" UVESYSML2_REPO_ROOT)
	target_compile_definitions(SysMLModelTests PRIVATE UNICODE _UNICODE UVESYSML2_MODEL_TESTS UVESYSML2_REPO_ROOT="${UVESYSML2_REPO_ROOT}")
	target_include_directories(SysMLModelTests PRIVATE ..)
	target_link_libraries(SysMLModelTests PRIVATE SysMLCore windowsapp)
	add_test(NAME SysMLModelTests COMMAND SysMLModelTests)

	add_executable(SysMLCoreBoundaryTests SysMLCoreBoundaryTests.cpp)
	target_link_libraries(SysMLCoreBoundaryTests PRIVATE SysMLCore)
	add_test(NAME SysMLCoreBoundaryTests COMMAND SysMLCoreBoundaryTests)

	add_executable(ViewpointBoundaryTests ViewpointBoundaryTests.cpp)
	target_link_libraries(ViewpointBoundaryTests PRIVATE Viewpoints)
	add_test(NAME ViewpointBoundaryTests COMMAND ViewpointBoundaryTests)
endif()
