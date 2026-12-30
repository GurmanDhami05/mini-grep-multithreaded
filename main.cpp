#include <atomic>
#include <fstream>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

struct Command {
    std::queue<std::string> filenames;
    std::string_view keyword = "";
};

void parseCommand(int &argc, char *argv[], Command &command) {
    command.keyword = argv[1];
    for (int i = 2; i < argc; ++i) {
        command.filenames.push(argv[i]);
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

void workerLoop(std::queue<std::string> &filenames,
                std::mutex &queueMutex,
                const std::string_view keyword,
                std::mutex &ioMutex,
                std::atomic<size_t> &totalMatches) {
    while (true) {
        std::string currentFile;
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            if (filenames.empty()) {
                break;
            }
            currentFile = std::move(filenames.front());
            filenames.pop();
        }
        searchFile(currentFile, keyword, ioMutex, totalMatches);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        std::cout << "file name or keyword not provided" << std::endl;
        return 1;
    }

    Command command;
    parseCommand(argc, argv, command);

    std::mutex ioMutex;
    std::mutex queueMutex;
    std::atomic<size_t> totalMatches{ 0 };

    std::vector<std::thread> workers;
    for (int i = 0; i < 4; i++) {
        workers.emplace_back(workerLoop,
                             std::ref(command.filenames),
                             std::ref(queueMutex),
                             command.keyword,
                             std::ref(ioMutex),
                             std::ref(totalMatches));
    }
    for (auto &worker : workers) {
        worker.join();
    }

    std::cout << "\n Total Matches: " << totalMatches << std::endl;
    return 0;
}
