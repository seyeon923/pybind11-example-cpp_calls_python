#include <thread>
#include <condition_variable>
#include <string_view>
#include <mutex>
#include <memory>
#include <queue>
#include <latch>
#include <chrono>
#include <vector>
#include <future>

#include <pybind11/subinterpreter.h>
#include <pybind11/embed.h>
#include <pybind11/numpy.h>

#include "spdlog/spdlog.h"

#include "algorithm_py.h"

namespace py = pybind11;

class PythonRuntime {
public:
    static PythonRuntime& Instance() {
        static PythonRuntime instance;
        return instance;
    }

    void Finalize() {
        spdlog::trace(
            "Waiting to lock thread_mutex_ in PythonRuntime::Finalize");
        std::lock_guard<std::mutex> thread_lg(thread_mutex_);
        spdlog::trace("Locked thread_mutex_ in PythonRuntime::Finalize");
        if (!thread_.joinable()) {  // Not initialized, or already finalize
            spdlog::trace(
                "Python runtime not initialized or already finalized.");
            return;
        }

        {
            spdlog::trace(
                "Locking finalize_request_mutex_ in PythonRuntime::Finalize");
            std::lock_guard<std::mutex> finalize_lg(finalize_request_mutex_);
            spdlog::trace(
                "Locked finalize_request_mutex_ in PythonRuntime::Finalize");
            finalize_requested_ = true;
            finalize_request_cv_.notify_one();
        }
        spdlog::trace(
            "Released finalize_request_mutex_ in PythonRuntime::Finalize");

        spdlog::trace(
            "Waiting for Python thread to join in PythonRuntime::Finalize");
        if (thread_.joinable()) {
            thread_.join();
            spdlog::trace("Python thread joined in PythonRuntime::Finalize");
        }
        spdlog::trace("Exited PythonRuntime::Finalize");
    }

    PythonRuntime(const PythonRuntime&) = delete;
    PythonRuntime& operator=(const PythonRuntime&) = delete;

private:
    PythonRuntime() { Initialize(); }
    ~PythonRuntime() { Finalize(); }

    void Initialize() {
        spdlog::trace(
            "Waiting to lock thread_mutex_ in PythonRuntime::Initialize");
        std::lock_guard<std::mutex> lock(thread_mutex_);
        spdlog::trace("Locked thread_mutex_ in PythonRuntime::Initialize");

        if (thread_.joinable()) {  // Already initialized
            spdlog::trace("Python runtime already initialized.");
            return;
        }

        thread_ = std::thread([this]() {
            // py::scoped_interpreter
            //     guard{};  // Start the interpreter and acquire GIL
            py::initialize_interpreter();
            spdlog::debug("Python interpreter initialized.");

            try {
                py::exec(std::string_view(
                    reinterpret_cast<const char*>(ALGORITHM_PY),
                    ALGORITHM_PY_SIZE));
                spdlog::trace("Python code(algorithm.py) executed.");
            } catch (const std::exception& e) {
                spdlog::error(
                    "Exception occurred while executing Python code: {}",
                    e.what());
            }
            initialize_latch_.count_down();

            gil_release_ = std::make_unique<py::gil_scoped_release>();
            spdlog::trace("GIL released.");

            std::unique_lock<std::mutex> lock(finalize_request_mutex_);
            finalize_request_cv_.wait(lock,
                                      [this]() { return finalize_requested_; });

            gil_release_.reset();
            spdlog::trace("GIL acquired for finalization.");

            py::finalize_interpreter();
            spdlog::debug("Python interpreter finalized.");

            finalize_requested_ = false;
        });

        initialize_latch_.wait();
    }

    std::latch initialize_latch_{1};
    std::thread thread_;
    std::mutex thread_mutex_;
    std::unique_ptr<py::gil_scoped_release> gil_release_;

    bool finalize_requested_ = false;
    std::mutex finalize_request_mutex_;
    std::condition_variable finalize_request_cv_;
};

inline static double Sleep(double duration) {
    py::gil_scoped_acquire acquire;
    return py::globals()["sleep"](duration).cast<double>();
}

int main() {
    spdlog::set_level(spdlog::level::trace);
    spdlog::set_pattern("[%H:%M:%S.%e] [%^%l%$] [thread %t] %v");

    auto& runtime = PythonRuntime::Instance();
    spdlog::debug("Python runtime initialized.");

    try {
        auto start = std::chrono::high_resolution_clock::now();
        double ret_sum = 0;
        for (int i = 0; i < 1000; i++) {
            ret_sum += Sleep(0.001);
        }
        auto end = std::chrono::high_resolution_clock::now();

        auto duration =
            std::chrono::duration_cast<std::chrono::milliseconds>(end - start)
                .count();
        spdlog::info("Total sleep time: {} ms, ret_sum: {}", duration, ret_sum);
        spdlog::info("Sum of return values: {}", ret_sum);

        start = std::chrono::high_resolution_clock::now();
        std::vector<std::future<double>> futures;
        futures.reserve(1000);
        for (int i = 0; i < 1000; i++) {
            futures.push_back(std::async(std::launch::async,
                                         static_cast<double (*)(double)>(Sleep),
                                         0.001));
        }
        ret_sum = 0;
        for (auto& future : futures) {
            ret_sum += future.get();
        }
        end = std::chrono::high_resolution_clock::now();

        duration =
            std::chrono::duration_cast<std::chrono::milliseconds>(end - start)
                .count();
        spdlog::info("Total sleep time (second run): {} ms, ret_sum: {}",
                     duration, ret_sum);
        spdlog::info("Sum of return values: {}", ret_sum);
    } catch (const std::exception& e) {
        spdlog::error("Exception occurred: {}", e.what());
    }

    runtime.Finalize();
}