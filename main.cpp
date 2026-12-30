#include <atomic>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

struct Command {
    std::vector<std::string> filenames;
    std::string_view keyword = "";
};

void parseCommand(int &argc, char *argv[], Command &command) {
    command.keyword = argv[1];
    for (int i = 2; i < argc; ++i) {
        command.filenames.push_back(argv[i]);
    }
}

void printloop(Command &command) {
    for (std::string file : command.filenames) {
        std::cout << file << "\n";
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

    std::vector<std::thread> workers;
    for (auto &filename : command.filenames) {
        workers.emplace_back(searchFile,
                             filename,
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
