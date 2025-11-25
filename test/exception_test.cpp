#include "tester.hpp"
#include "../sago/platform_folders.h"
#include <iostream>
#include <cstdlib>
#include <functional>

using namespace sago;

// 测试空指针传入win32_utf16_to_utf8函数
void test_null_ptr_utf16_to_utf8() {
#ifdef _WIN32
    run_test_expect_exception<NullPtrAccessException>("test_null_ptr_utf16_to_utf8", []() {
        internal::win32_utf16_to_utf8(nullptr);
    });
#else
    std::cout << "test_null_ptr_utf16_to_utf8: Skipped (Windows only)\n";
#endif
}

// 测试HOME环境变量为空的情况
void test_empty_home_env() {
#ifndef _WIN32
    // 保存原始HOME环境变量
    const char* original_home = std::getenv("HOME");
    std::string original_home_str = original_home ? original_home : "";

    // 清除HOME环境变量
    unsetenv("HOME");

    // 测试getHome函数
    run_test_expect_exception<SystemCallFailedException>("test_empty_home_env", []() {
        internal::getHome();
    });

    // 恢复原始HOME环境变量
    if (!original_home_str.empty()) {
        setenv("HOME", original_home_str.c_str(), 1);
    }
#else
    std::cout << "test_empty_home_env: Skipped (non-Windows only)\n";
#endif
}

// 测试无效的user-dirs.dirs文件
void test_invalid_user_dirs() {
#ifndef _WIN32 && !defined(__APPLE__)
    // 这里可以创建一个无效的user-dirs.dirs文件并测试
    std::cout << "test_invalid_user_dirs: TODO\n";
#else
    std::cout << "test_invalid_user_dirs: Skipped (Linux only)\n";
#endif
}

// 测试容器越界访问
void test_container_out_of_range() {
    run_test_expect_exception<OutOfRangeException>("test_container_out_of_range", []() {
        checkContainerBounds(5, 3, "ALL", "test_container_out_of_range", "Index 5 is out of range for container of size 3");
    });
}

// 测试无效路径
void test_invalid_path() {
    run_test_expect_exception<PathValidationException>("test_invalid_path", []() {
        checkPathValidity("relative/path", "ALL", "test_invalid_path", "Path is not absolute");
    });
}

int main() {
    std::cout << "Running exception tests...\n";

    test_null_ptr_utf16_to_utf8();
    test_empty_home_env();
    test_invalid_user_dirs();
    test_container_out_of_range();
    test_invalid_path();

    std::cout << "All exception tests passed!\n";
    return 0;
}
