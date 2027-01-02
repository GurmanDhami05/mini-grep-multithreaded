#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

void searchFile(const std::string &filename,
                const std::string_view keyword,
                std::mutex &ioMutex,
                std::atomic<size_t> &totalMatches);

class ThreadPool {
  private:
    std::vector<std::thread> workers;
    std::condition_variable cv;
    std::queue<std::string> tasks;
    std::mutex queueMutex;
    bool stop = false;
    std::string_view keyword;
    std::mutex &ioMutex;
    std::atomic<size_t> &totalMatches;

    void workerLoop() {
        while (true) {
            std::string currentFile;
            {
                std::unique_lock<std::mutex> ul(queueMutex);
                cv.wait(ul, [&] { return !tasks.empty() || stop; });
                if (tasks.empty() && stop) {
                    break;
                }
                currentFile = std::move(tasks.front());
                tasks.pop();
            }
            searchFile(currentFile, keyword, ioMutex, totalMatches);
        }
    }

  public:
    ThreadPool(size_t numThreads,
               std::string_view keyword,
               std::mutex &ioMutex,
               std::atomic<size_t> &totalMatches)
        : keyword(keyword), ioMutex(ioMutex), totalMatches(totalMatches) {
        for (int i = 0; i < numThreads; ++i) {
            workers.emplace_back(&ThreadPool::workerLoop, this);
        }
    }

    void enqueue(std::string filename) {
        std::lock_guard<std::mutex> lock(queueMutex);
        tasks.push(filename);
        cv.notify_one();
    }

    ~ThreadPool() {
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            stop = true;
        }
        cv.notify_all();
        for (auto &worker : workers) {
            worker.join();
        }
    }
};

void searchFile(const std::string &filename,
                const std::string_view keyword,
                std::mutex &ioMutex,
                std::atomic<size_t> &totalMatches) {
    std::ifstream file(filename);
    if (!file) {
        std::lock_guard<std::mutex> lock(ioMutex);
        std::cerr << "Error opening file: " << filename << "\n";
        return;
    }

    std::string line;
    int count = 0;
    size_t ln = 1;
    while (std::getline(file, line)) {
        if (line.find(keyword) != std::string::npos) {
            std::lock_guard<std::mutex> lock(ioMutex);
            // std::cout << "[" << filename << ":" << ln << "]: " << line <<
            // "\n";
            count++;
        }
        ln++;
    }

    totalMatches += count;
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        std::cout << "file name or keyword not provided" << std::endl;
        return 1;
    }

    std::string_view keyword = argv[1];

    std::mutex ioMutex;
    std::atomic<size_t> totalMatches{ 0 };

    const std::chrono::time_point start{ std::chrono::steady_clock::now() };
    {
        ThreadPool pool(std::max(1u, std::thread::hardware_concurrency()),
                        keyword,
                        ioMutex,
                        totalMatches);
        std::error_code ec;
        for (int i = 2; i < argc; ++i) {
            if (!std::filesystem::exists(argv[i], ec)) {
                std::lock_guard<std::mutex> lock(ioMutex);
                std::cerr << "file: " << argv[i] << " does not exist\n";
                continue;
            }
            if (std::filesystem::is_directory(argv[i], ec)) {
                for (const std::filesystem::directory_entry &dir_entry :
                     std::filesystem::recursive_directory_iterator(
                         argv[i],
                         std::filesystem::directory_options::
                             skip_permission_denied,
                         ec)) {
                    if (dir_entry.is_regular_file(ec)) {
                        pool.enqueue(dir_entry.path().string());
                    }
                }
            }
            if (std::filesystem::is_regular_file(argv[i], ec)) {
                std::string path = std::filesystem::path(argv[i]).string();
                pool.enqueue(path);
            }
        }
    }

    const std::chrono::time_point end{ std::chrono::steady_clock::now() };
    const std::chrono::milliseconds duration =
        std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "Execution Time: " << duration.count() << " milliseconds"
              << std::endl;

    std::cout << "\n Total Matches: " << totalMatches << std::endl;
    return 0;
}
