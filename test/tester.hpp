#ifndef SAGO_TEST_HPP
#define SAGO_TEST_HPP

#include <string>
#include <vector>
#include <exception>
#include <typeinfo>

// std::string is expected input
void run_test(const std::string&);

// A special overload for the two funcs that take a vector
void run_test(const std::vector<std::string>&);

// 测试预期抛出异常的函数模板
template<typename ExceptionType>
void run_test_expect_exception(const std::string& name, const std::function<void()>& func) {
    try {
        func();
        // 如果没有抛出异常，测试失败
        std::cerr << "Test " << name << " failed: Expected exception of type " << typeid(ExceptionType).name() << " but none was thrown\n";
        std::exit(EXIT_FAILURE);
    }
    catch (const ExceptionType& e) {
        // 捕获到预期类型的异常，测试通过
        std::cout << "Test " << name << " passed: Caught expected exception: " << e.what() << "\n";
    }
    catch (const std::exception& e) {
        // 捕获到其他类型的异常，测试失败
        std::cerr << "Test " << name << " failed: Expected exception of type " << typeid(ExceptionType).name() << " but caught " << typeid(e).name() << ": " << e.what() << "\n";
        std::exit(EXIT_FAILURE);
    }
    catch (...) {
        // 捕获到非标准异常，测试失败
        std::cerr << "Test " << name << " failed: Expected exception of type " << typeid(ExceptionType).name() << " but caught unknown exception\n";
        std::exit(EXIT_FAILURE);
    }
}

// 测试预期抛出任何异常的函数
void run_test_expect_any_exception(const std::string& name, const std::function<void()>& func) {
    try {
        func();
        // 如果没有抛出异常，测试失败
        std::cerr << "Test " << name << " failed: Expected exception but none was thrown\n";
        std::exit(EXIT_FAILURE);
    }
    catch (const std::exception& e) {
        // 捕获到标准异常，测试通过
        std::cout << "Test " << name << " passed: Caught expected exception: " << e.what() << "\n";
    }
    catch (...) {
        // 捕获到非标准异常，测试通过
        std::cout << "Test " << name << " passed: Caught expected unknown exception\n";
    }
}

#endif
