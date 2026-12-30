#include <atomic>
#include <condition_variable>
#include <fstream>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

void searchFile(const std::string &filename,
                const std::string_view keyword,
                std::mutex &ioMutex,
                std::atomic<size_t> &totalMatches);

struct Command {
    std::vector<std::string> filenames;
    std::string_view keyword = "";
};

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

void parseCommand(int &argc, char *argv[], Command &command) {
    command.keyword = argv[1];
    for (int i = 2; i < argc; ++i) {
        command.filenames.push_back(argv[i]);
    }
}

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
            std::cout << "[" << filename << ":" << ln << "]: " << line << "\n";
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

    Command command;
    parseCommand(argc, argv, command);

    std::mutex ioMutex;
    std::atomic<size_t> totalMatches{ 0 };

    {
        ThreadPool pool(4, command.keyword, ioMutex, totalMatches);
        for (auto &filename : command.filenames) {
            pool.enqueue(filename);
        }
    }

    std::cout << "\n Total Matches: " << totalMatches << std::endl;
    return 0;
}
