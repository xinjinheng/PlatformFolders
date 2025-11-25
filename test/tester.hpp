#ifndef SAGO_TEST_HPP
#define SAGO_TEST_HPP

#include <string>
#include <vector>
#include <stdexcept>

// std::string is expected input
void run_test(const std::string&);

// A special overload for the two funcs that take a vector
void run_test(const std::vector<std::string>&);

// 模板函数，用于测试预期抛出特定异常的情况
template <typename ExceptionType>
void run_test_expect_exception(const std::string& test_name, const std::function<void()>& test_func) {
    try {
        test_func();
        // 如果没有抛出异常，测试失败
        std::cerr << "Test failed: " << test_name << ": Expected exception of type " << typeid(ExceptionType).name() << " but none was thrown\n";
        std::exit(EXIT_FAILURE);
    } catch (const ExceptionType& e) {
        // 捕获到预期的异常，测试通过
        std::cout << "Test passed: " << test_name << ": Caught expected exception: " << e.what() << "\n";
    } catch (const std::exception& e) {
        // 捕获到其他类型的异常，测试失败
        std::cerr << "Test failed: " << test_name << ": Expected exception of type " << typeid(ExceptionType).name() << " but caught " << typeid(e).name() << ": " << e.what() << "\n";
        std::exit(EXIT_FAILURE);
    } catch (...) {
        // 捕获到非标准异常，测试失败
        std::cerr << "Test failed: " << test_name << ": Expected exception of type " << typeid(ExceptionType).name() << " but caught unknown exception\n";
        std::exit(EXIT_FAILURE);
    }
}

#endif
