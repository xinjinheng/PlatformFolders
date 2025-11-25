#include "tester.hpp"
#include "sago/platform_folders.h"
#include <iostream>
#include <cstdlib>
#include <functional>

using namespace sago;

// 测试空指针传入win32_utf16_to_utf8函数
void test_nullptr_utf16_to_utf8() {
#ifdef _WIN32
    run_test_expect_exception<NullPtrAccessException>("test_nullptr_utf16_to_utf8", []() {
        internal::win32_utf16_to_utf8(nullptr);
    });
#else
    std::cout << "test_nullptr_utf16_to_utf8: Skipped (Windows only)\n";
#endif
}

// 测试HOME环境变量为空的情况
void test_empty_home_env() {
#ifndef _WIN32
    // 保存原始HOME环境变量
    const char* original_home = std::getenv("HOME");
    std::string original_home_str;
    if (original_home) {
        original_home_str = original_home;
        //  unset HOME环境变量
        unsetenv("HOME");
    }
    
    try {
        run_test_expect_any_exception("test_empty_home_env", []() {
            internal::getHome();
        });
    }
    finally {
        // 恢复原始HOME环境变量
        if (!original_home_str.empty()) {
            setenv("HOME", original_home_str.c_str(), 1);
        }
    }
#else
    std::cout << "test_empty_home_env: Skipped (Non-Windows only)\n";
#endif
}

// 测试无效的XDG环境变量（相对路径）
void test_invalid_xdg_env_relative() {
#ifndef _WIN32 && !defined(__APPLE__)
    // 保存原始XDG_DATA_HOME环境变量
    const char* original_xdg_data_home = std::getenv("XDG_DATA_HOME");
    std::string original_xdg_data_home_str;
    if (original_xdg_data_home) {
        original_xdg_data_home_str = original_xdg_data_home;
    }
    
    // 设置无效的XDG_DATA_HOME环境变量（相对路径）
    setenv("XDG_DATA_HOME", "relative/path", 1);
    
    try {
        run_test_expect_exception<EnvVarInvalidException>("test_invalid_xdg_env_relative", []() {
            getDataHome();
        });
    }
    finally {
        // 恢复原始XDG_DATA_HOME环境变量
        if (!original_xdg_data_home_str.empty()) {
            setenv("XDG_DATA_HOME", original_xdg_data_home_str.c_str(), 1);
        } else {
            unsetenv("XDG_DATA_HOME");
        }
    }
#else
    std::cout << "test_invalid_xdg_env_relative: Skipped (Linux only)\n";
#endif
}

// 测试无效的XDG环境变量（空字符串）
void test_invalid_xdg_env_empty() {
#ifndef _WIN32 && !defined(__APPLE__)
    // 保存原始XDG_CONFIG_HOME环境变量
    const char* original_xdg_config_home = std::getenv("XDG_CONFIG_HOME");
    std::string original_xdg_config_home_str;
    if (original_xdg_config_home) {
        original_xdg_config_home_str = original_xdg_config_home;
    }
    
    // 设置无效的XDG_CONFIG_HOME环境变量（空字符串）
    setenv("XDG_CONFIG_HOME", "", 1);
    
    try {
        run_test_expect_exception<EnvVarInvalidException>("test_invalid_xdg_env_empty", []() {
            getConfigHome();
        });
    }
    finally {
        // 恢复原始XDG_CONFIG_HOME环境变量
        if (!original_xdg_config_home_str.empty()) {
            setenv("XDG_CONFIG_HOME", original_xdg_config_home_str.c_str(), 1);
        } else {
            unsetenv("XDG_CONFIG_HOME");
        }
    }
#else
    std::cout << "test_invalid_xdg_env_empty: Skipped (Linux only)\n";
#endif
}

// 测试错误日志回调
void test_error_logger() {
    bool logger_called = false;
    std::string logged_message;
    
    // 设置自定义错误日志回调
    setErrorLogger([&](const std::string& message) {
        logger_called = true;
        logged_message = message;
        std::cout << "Custom error logger called: " << message << "\n";
    });
    
#ifdef _WIN32
    // 在Windows上测试错误日志
    try {
        internal::win32_utf16_to_utf8(nullptr);
    }
    catch (...) {
        // 忽略异常，只检查日志是否被调用
    }
#else
    // 在非Windows上测试错误日志
    const char* original_xdg_cache_home = std::getenv("XDG_CACHE_HOME");
    std::string original_xdg_cache_home_str;
    if (original_xdg_cache_home) {
        original_xdg_cache_home_str = original_xdg_cache_home;
    }
    
    setenv("XDG_CACHE_HOME", "relative/path", 1);
    
    try {
        getCacheDir();
    }
    catch (...) {
        // 忽略异常，只检查日志是否被调用
    }
    
    if (!original_xdg_cache_home_str.empty()) {
        setenv("XDG_CACHE_HOME", original_xdg_cache_home_str.c_str(), 1);
    } else {
        unsetenv("XDG_CACHE_HOME");
    }
#endif
    
    // 检查日志是否被调用
    if (logger_called) {
        std::cout << "test_error_logger passed: Error logger was called with message: " << logged_message << "\n";
    } else {
        std::cerr << "test_error_logger failed: Error logger was not called\n";
        std::exit(EXIT_FAILURE);
    }
    
    // 清除错误日志回调
    setErrorLogger(nullptr);
}

// 测试平台标识获取
void test_get_current_platform() {
    PlatformId platform = getCurrentPlatform();
    
#ifdef _WIN32
    if (platform != PlatformId::WIN32) {
        std::cerr << "test_get_current_platform failed: Expected WIN32 but got " << static_cast<int>(platform) << "\n";
        std::exit(EXIT_FAILURE);
    }
#elif defined(__APPLE__)
    if (platform != PlatformId::MACOS) {
        std::cerr << "test_get_current_platform failed: Expected MACOS but got " << static_cast<int>(platform) << "\n";
        std::exit(EXIT_FAILURE);
    }
#else
    if (platform != PlatformId::LINUX) {
        std::cerr << "test_get_current_platform failed: Expected LINUX but got " << static_cast<int>(platform) << "\n";
        std::exit(EXIT_FAILURE);
    }
#endif
    
    std::cout << "test_get_current_platform passed: Got expected platform " << static_cast<int>(platform) << "\n";
}

int main() {
    std::cout << "Running exception tests...\n\n";
    
    test_get_current_platform();
    test_error_logger();
    test_nullptr_utf16_to_utf8();
    test_empty_home_env();
    test_invalid_xdg_env_relative();
    test_invalid_xdg_env_empty();
    
    std::cout << "\nAll exception tests passed!\n";
    return EXIT_SUCCESS;
}
