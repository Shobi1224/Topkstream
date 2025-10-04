cmake_minimum_required(VERSION 3.5)
project(topkstream)

# Set Cxx 11 standard
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++20 -Wall")

# Boost is needed
find_package( Boost 1.40 COMPONENTS program_options REQUIRED )
include_directories( ${Boost_INCLUDE_DIR} )

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake-modules/")
include(AddTargetDefinitions)
include(GetGitRevisionDescription)
get_git_head_revision(GIT_REFSPEC GIT_SHA1)

if(DEBUG_5000)
	add_definitions(-DDEBUG_5000=1)
endif()

if(TOPKSTREAM_VERIFY)
	add_definitions(-DTOPKSTREAM_VERIFY=1)
endif()

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/GitSHA1.cxx.in" "${CMAKE_CURRENT_BINARY_DIR}/GitSHA1.cpp" @ONLY)

add_executable(topkstream 
			main.cxx
			timing.cxx
			cmdline_topkstream_static.cxx
			cmdline_topkstream.cxx
			${CMAKE_CURRENT_BINARY_DIR}/GitSHA1.cpp
)
target_link_libraries( topkstream ${Boost_LIBRARIES}  )
