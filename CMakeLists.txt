cmake_minimum_required(VERSION 3.21)
project(sample CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(getcomportlist STATIC
	GetComPortList.cpp
	GetComPortList.h
	PortIdentification.cpp
	PortIdentification.h
) # END
target_include_directories(getcomportlist PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(WIN32)
	target_link_libraries(getcomportlist PUBLIC setupapi cfgmgr32 advapi32)
endif()

add_executable(sample main.cpp)
target_link_libraries(sample PRIVATE getcomportlist)

enable_testing()
add_executable(test_identification tests/test_identification.cpp)
target_link_libraries(test_identification PRIVATE getcomportlist)
add_test(NAME identification COMMAND test_identification)
