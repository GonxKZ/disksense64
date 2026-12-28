#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include "core/scan/scanner.h"
#include "core/index/lsm_index.h"
#include "core/ops/dedupe.h"
#include "core/model/model.h"
#include "libs/utils/utils.h"
#include "core/cleanup/cleanup.h"
#include "platform/util/paths.h"
#include <fstream>

void printUsage(const char* programName) {
    std::cout << "DiskSense64 - Cross-Platform Disk Analysis Suite" << std::endl;
    std::cout << "Version: " DISKSENSE_VERSION << std::endl;
    std::cout << std::endl;
    std::cout << "Usage: " << programName << " <command> [options] <directory>" << std::endl;
    std::cout << std::endl;
    std::cout << "Commands:" << std::endl;
    std::cout << "  scan     - Scan directory and build index" << std::endl;
    std::cout << "  dedupe   - Find duplicates (not finished yet)" << std::endl;
    std::cout << "  similar  - Find similar files (images/audio)" << std::endl;
    std::cout << "  cleanup  - List residue files" << std::endl;
    std::cout << "  treemap  - Generate treemap visualization (GUI only)" << std::endl;
    std::cout << std::endl;
    std::cout << "Options for dedupe:" << std::endl;
    std::cout << "  --min-size=<bytes>                        Minimum file size to consider (default: 1024)" << std::endl;
    std::cout << std::endl;
    std::cout << "Examples:" << std::endl;
    std::cout << "  " << programName << " scan /home/user/Documents" << std::endl;
    std::cout << "  " << programName << " cleanup /home/user/Downloads" << std::endl;
    std::cout << "  " << programName << " similar /home/user/Pictures" << std::endl;
}

// These can overwrite or lose files that nobody chose, so they do not run until they are fixed
bool isOff(const std::string& command, const std::string& argument) {
    if (command == "dedupe")
        return argument.starts_with("--action") && argument != "--action=simulate";
    if (command == "cleanup")
        return argument == "--simulate=0" || argument.starts_with("--undo-quarantine");
    return command == "secure-delete";
}

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << "DiskSense64 " DISKSENSE_VERSION << std::endl;
        return 0;
    }

    if (argc < 3) {
        printUsage(argv[0]);
        return 1;
    }

    std::string command(argv[1]);
    std::string path_str(argv[2]);

    for (int i = 2; i < argc; i++) {
        if (isOff(command, argv[i])) {
            std::cerr << command << " " << argv[i] << " is off in this version: it can overwrite or lose files that "
                      << "you did not choose. See docs/guia/" << (command == "dedupe" ? "duplicados.md" : "limpieza.md")
                      << std::endl;
            return 1;
        }
    }

    // Convert to platform-specific path
    std::string platform_path = FileUtils::to_platform_path(path_str);

    std::string index_path = platform::data_folder().string();

    std::cout << "DiskSense64 - Starting analysis of: " << StringUtils::printable(platform_path) << std::endl;
    std::cout << std::endl;

    auto start_time = std::chrono::high_resolution_clock::now();

    if (command == "scan") {
        // Create index
        LSMIndex index(index_path);
        
        // Scan directory
        Scanner scanner;
        ScanOptions options;
        options.computeHeadTail = true;
        options.computeFullHash = false;
        
        uint64_t file_count = 0;
        scanner.scanVolume(platform_path, options, 
                          [&index, &file_count](const ScanEvent& event) {
            if (event.type == ScanEventType::FileAdded) {
                index.put(event.fileEntry);
                file_count++;
                
                if (file_count % 1000 == 0) {
                    std::cout << "Processed " << file_count << " files...\r" << std::flush;
                }
            }
        });

        index.flush();
        
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);

        std::cout << "Scan completed! Processed " << file_count << " files in " << duration.count() << " ms."
                  << std::endl;
    } 
    else if (command == "dedupe") {
        // Load index
        LSMIndex index(index_path);
        
        // Parse options
        DedupeOptions options;
        options.simulateOnly = true;
        options.minFileSize = 1024; // 1KB minimum
        
        // Parse command line arguments for options
        for (int i = 3; i < argc; i++) {
            std::string arg(argv[i]);
            if (arg.rfind("--min-size=", 0) == 0) {
                try {
                    options.minFileSize = std::stoull(arg.substr(11));
                } catch (...) {
                    std::cerr << "Invalid min-size value: " << arg << std::endl;
                    return 1;
                }
            }
        }
        
        std::cout << "Finding duplicates with minimum size: " << options.minFileSize << " bytes" << std::endl;
        std::cout << "Running in simulation mode (no changes will be made)" << std::endl;
        std::cout << std::endl;
        
        // Find duplicates
        Deduplicator deduper(index);
        auto groups = deduper.findDuplicates(options);
        
        std::cout << "Found " << groups.size() << " duplicate groups." << std::endl;
        
        // Print statistics
        const auto& stats = deduper.getStats();
        std::cout << "Total files analyzed: " << stats.totalFiles << std::endl;
        std::cout << "Duplicate files found: " << stats.duplicateFiles << std::endl;
        std::cout << "Potential space savings: " << stats.potentialSavings << " bytes (" 
                  << (stats.potentialSavings / (1024.0 * 1024.0)) << " MB)" << std::endl;

        if (groups.empty()) {
            std::cerr << "The search for duplicates is not finished: this version finds none, even if there are. "
                      << "See docs/guia/duplicados.md" << std::endl;
            return 1;
        }
    }
    else if (command == "similar") {
        std::cout << "Similarity detection feature not yet implemented in this version." << std::endl;
        std::cout << "This feature will be available in a future release." << std::endl;
    }
    else if (command == "cleanup") {
        // Residue cleanup
        // options: --older-than=30 --extensions=.tmp,.log --remove-empty-dirs=1
        CleanupOptions copt;
        copt.simulateOnly = true;
        copt.olderThanDays = 0;
        copt.removeEmptyDirs = true;
        for (int i = 3; i < argc; i++) {
            std::string arg(argv[i]);
            if (arg.rfind("--older-than=", 0) == 0) {
                try {
                    copt.olderThanDays = std::stoi(arg.substr(13));
                } catch (...) {
                    std::cerr << "Invalid older-than value: " << arg << std::endl;
                    return 1;
                }
            } else if (arg.rfind("--extensions=", 0) == 0) {
                copt.extensions.clear();
                std::string list = arg.substr(13);
                size_t start = 0;
                while (start < list.size()) {
                    size_t comma = list.find(',', start);
                    std::string ext = list.substr(start, comma == std::string::npos ? std::string::npos : (comma - start));
                    if (!ext.empty()) copt.extensions.push_back(ext);
                    if (comma == std::string::npos) break;
                    start = comma + 1;
                }
            } else if (arg.rfind("--remove-empty-dirs=", 0) == 0) {
                copt.removeEmptyDirs = (arg.substr(20) != "0");
            }
        }

        auto report = cleanup_analyze(platform_path, copt);
        std::cout << "Residue candidates: " << report.candidates.size() << std::endl;
        std::cout << "Total potential cleanup: " << report.totalSize << " bytes" << std::endl;
        for (const auto& c : report.candidates) {
            std::cout << (c.isDirectory ? "[DIR]  " : "[FILE] ") << StringUtils::printable(c.path) << " ("
                      << c.sizeBytes << ")" << std::endl;
        }
        std::cout << "Simulation only. No changes were made." << std::endl;
    }
    else if (command == "scan" || command == "dedupe") {
        // existing branches above
    }
    else if (command == "export") {
        // Export index to JSON or CSV
        if (argc < 4) {
            std::cerr << "Usage: " << argv[0] << " export <json|csv> <output_path>" << std::endl;
            return 1;
        }
        std::string format = argv[2];
        std::string outPath = argv[3];
        LSMIndex index(index_path);
        auto files = index.all();
        if (files.empty()) {
            std::cerr << "Nothing to export: there is no saved scan. See docs/guia/indice.md" << std::endl;
            return 1;
        }
        if (format == "json") {
            std::ofstream out(outPath);
            out << "[\n";
            for (size_t i = 0; i < files.size(); ++i) {
                const auto& f = files[i];
                out << "  {\"path\":\"" << f.fullPath << "\",\"size\":" << f.sizeLogical << "}";
                if (i + 1 < files.size()) out << ",";
                out << "\n";
            }
            out << "]\n";
        } else if (format == "csv") {
            std::ofstream out(outPath);
            out << "path,size\n";
            for (const auto& f : files) {
                out << '"' << f.fullPath << "\"," << f.sizeLogical << "\n";
            }
        } else {
            std::cerr << "Unsupported format: " << format << std::endl;
            return 1;
        }
        std::cout << "Exported " << files.size() << " entries to " << outPath << std::endl;
    } else if (command == "treemap") {
        std::cout << "Treemap visualization not available in CLI." << std::endl;
        std::cout << "Use the GUI application for visualization." << std::endl;
    } else {
        std::cerr << "Unknown command: " << command << std::endl;
        printUsage(argv[0]);
        return 1;
    }

    return 0;
}
