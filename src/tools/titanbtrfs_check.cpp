#include "titanbtrfs/btrfs.hpp"
#include "titanbtrfs/device.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <iomanip>

using namespace titanbtrfs;

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "========================================================================\n";
        std::cout << "        TitanBtrfs Inspection & Integrity Scrubber Utility              \n";
        std::cout << "========================================================================\n\n";
        std::cout << "Usage: titanbtrfs_check <image_path_or_device> [options]\n\n";
        std::cout << "Options:\n";
        std::cout << "  --repair, /f      Perform automated self-healing repair on damaged structures\n";
        std::cout << "  --subvols         List all subvolumes and snapshots\n";
        std::cout << "  --ls <path>       List entries in a directory inside the mounted volume\n";
        std::cout << "  --cat <path>      Output raw file contents from the mounted volume to stdout\n";
        std::cout << "  --verbose         Display detailed B-tree node statistics\n\n";
        std::cout << "Examples:\n";
        std::cout << "  titanbtrfs_check btrfs_disk.img\n";
        std::cout << "  titanbtrfs_check btrfs_disk.img --subvols\n";
        std::cout << "  titanbtrfs_check btrfs_disk.img --ls /\n";
        std::cout << "  titanbtrfs_check btrfs_disk.img --cat /hello.txt\n";
        std::cout << "  titanbtrfs_check \\\\.\\PhysicalDrive2 --repair\n\n";
        return 0;
    }

    std::string devicePath = argv[1];
    bool doRepair = false;
    bool showSubvols = false;
    bool verbose = false;
    std::string lsPath;
    std::string catPath;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--repair" || arg == "/f" || arg == "-r") {
            doRepair = true;
        } else if (arg == "--subvols" || arg == "-s") {
            showSubvols = true;
        } else if (arg == "--verbose" || arg == "-v") {
            verbose = true;
        } else if (arg == "--ls" && i + 1 < argc) {
            lsPath = argv[++i];
        } else if (arg == "--cat" && i + 1 < argc) {
            catPath = argv[++i];
        }
    }

    if (!std::filesystem::exists(devicePath) && devicePath.find("\\\\.\\") != 0) {
        std::cerr << "[-] Error: Specified image or device path does not exist: " << devicePath << "\n";
        return 1;
    }

    try {
        auto dev = std::make_shared<FileBlockDevice>(devicePath, 0);
        BtrfsFileSystem fs(dev);

        if (!catPath.empty()) {
            if (!fs.mount()) {
                std::cerr << "[-] Error: Failed to mount Btrfs image: " << devicePath << "\n";
                return 1;
            }
            BtrfsFileInfo info{};
            if (!fs.getFileInfo(catPath, info) || info.isDirectory) {
                std::cerr << "[-] Error: File not found or is a directory: " << catPath << "\n";
                return 1;
            }
            std::vector<uint8_t> data;
            size_t bytesRead = 0;
            if (!fs.readFile(catPath, 0, static_cast<size_t>(info.size), data, bytesRead) ||
                bytesRead != static_cast<size_t>(info.size)) {
                std::cerr << "[-] Error: Failed to read verified file data: " << catPath << "\n";
                return 1;
            }
            if (!data.empty()) {
                std::cout.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
            }
            return std::cout.good() ? 0 : 1;
        }

        if (!lsPath.empty()) {
            if (!fs.mount()) {
                std::cerr << "[-] Error: Failed to mount Btrfs image: " << devicePath << "\n";
                return 1;
            }
            std::vector<BtrfsDirEntry> entries;
            if (!fs.listDirectory(lsPath, entries)) {
                std::cerr << "[-] Error: Failed to list directory: " << lsPath << "\n";
                return 1;
            }
            for (const auto& entry : entries) {
                std::cout << ((entry.fileType == BTRFS_FT_DIR) ? "DIR  " : "FILE ")
                          << std::setw(10) << entry.size << "  " << entry.name << "\n";
            }
            return 0;
        }

        std::cout << "[*] Inspecting Btrfs device: " << devicePath << "\n";

        if (!fs.mount()) {
            std::cerr << "[-] Warning: Standard mount failed or superblock checksum is invalid.\n";
            if (doRepair) {
                std::cout << "[*] Attempting automated self-healing repair (--repair)...\n";
                BtrfsScrubReport report{};
                if (fs.repair(report)) {
                    std::cout << "[+] Self-healing repair complete! Superblock reconstructed.\n";
                    if (!fs.mount()) {
                        std::cerr << "[-] Error: Remounting repaired volume failed.\n";
                        return 1;
                    }
                } else {
                    std::cerr << "[-] Error: Repair engine could not restore volume.\n";
                    return 1;
                }
            } else {
                std::cerr << "[-] Hint: Run with '--repair' to automatically restore damaged structures.\n";
                return 1;
            }
        }

        std::cout << "[+] Btrfs Volume Mounted Successfully!\n";
        std::cout << "    Volume Label: " << fs.getLabel() << "\n";
        std::cout << "    Total Size:   " << (fs.getTotalBytes() / (1024 * 1024)) << " MB\n";
        std::cout << "    Bytes Used:   " << fs.getBytesUsed() << " bytes\n";
        std::cout << "    Sector Size:  " << fs.getSectorSize() << " bytes\n";
        std::cout << "    Node Size:    " << fs.getNodeSize() << " bytes\n";
        std::cout << "    Generation:   " << fs.getGeneration() << "\n";

        std::cout << "\n[*] Auditing B-Trees and Castagnoli CRC32C checksums...\n";
        BtrfsScrubReport scrubReport{};
        bool scrubOk = fs.scrub(scrubReport);

        std::cout << "    Blocks Scanned:  " << scrubReport.totalBlocksScanned << "\n";
        std::cout << "    Bytes Verified:  " << scrubReport.totalBytesVerified << "\n";
        std::cout << "    Checksum Errors: " << scrubReport.checksumErrors << "\n";
        std::cout << "    Superblock OK:   " << (scrubReport.superblockValid ? "YES" : "NO") << "\n";
        std::cout << "    Tree Roots OK:   " << (scrubReport.treeRootsValid ? "YES" : "NO") << "\n";

        if (showSubvols || verbose) {
            std::cout << "\n[*] Subvolume & Snapshot Hierarchy:\n";
            std::vector<BtrfsSubvolumeInfo> subvols;
            fs.listSubvolumes(subvols);
            for (const auto& sub : subvols) {
                std::cout << "    - Subvol ID " << sub.id
                          << " [Parent " << sub.parent_id << "]: \""
                          << sub.name << "\" ("
                          << (sub.is_snapshot ? "Snapshot" : "Subvolume")
                          << ", Generation " << sub.generation << ")\n";
            }
        }

        if (!scrubOk) {
            std::cerr << "\n[-] Integrity Violations Detected:\n";
            for (const auto& err : scrubReport.errors) {
                std::cerr << "    ! " << err << "\n";
            }

            if (doRepair) {
                std::cout << "\n[*] Executing automated self-healing repair (--repair)...\n";
                BtrfsScrubReport repResult{};
                if (fs.repair(repResult)) {
                    std::cout << "[+] Repaired " << repResult.tornWritesFixed << " damaged structures.\n";
                    std::cout << "[+] Status: HEALTHY (Repaired)\n";
                    return 0;
                }
            }
            std::cout << "\n[-] Status: CORRUPTED (Run with '--repair' to fix)\n";
            return 1;
        }

        std::cout << "\n[+] Status: CLEAN (100% Verified)\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[-] Exception: " << ex.what() << "\n";
        return 1;
    }
}
