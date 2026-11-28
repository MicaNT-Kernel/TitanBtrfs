#include "titanbtrfs/btrfs.hpp"
#include "titanbtrfs/device.hpp"
#include "titanbtrfs/compression.hpp"
#include "titanbtrfs/ipc.hpp"
#ifdef _WIN32
#include "titanbtrfs/winfsp_bridge.hpp"
#endif
#include <iostream>
#include <vector>
#include <string>
#include <cassert>
#include <filesystem>
#include <cstring>

using namespace titanbtrfs;

#define TEST_ASSERT(cond, msg) \
    do { \
        if (!(cond)) { \
            std::cerr << "[-] Assertion FAILED: " << msg << " (" << #cond << ") at " << __FILE__ << ":" << __LINE__ << "\n"; \
            return false; \
        } \
    } while (0)

bool Test_CRC32C_Castagnoli() {
    std::cout << "[*] Running Test_CRC32C_Castagnoli...\n";
    // Standard test vector for Castagnoli CRC32C: "123456789" -> 0xE3069283
    const char* testStr = "123456789";
    uint32_t crc = Crc32c::Calculate(testStr, 9);
    TEST_ASSERT(crc == 0xE3069283U, "CRC32C Castagnoli standard test vector mismatch");
    std::cout << "    [PASS] Castagnoli CRC32C standard test vector verified (0xE3069283)\n";
    return true;
}

bool Test_Superblock_Validation_And_Magic() {
    std::cout << "[*] Running Test_Superblock_Validation_And_Magic...\n";
    std::string imgPath = "test_sb.img";
    uint64_t sizeBytes = 32 * 1024 * 1024; // 32 MB

    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);

    TEST_ASSERT(fs.format(sizeBytes, 4096, 16384, "TEST_BTRFS"), "Format failed");

    // Read back raw superblock from disk at 64 KiB
    BtrfsSuperBlock sb{};
    TEST_ASSERT(dev->read(BTRFS_SUPER_INFO_OFFSET, &sb, sizeof(sb)), "Failed to read raw superblock");
    TEST_ASSERT(std::memcmp(sb.magic, BTRFS_MAGIC_STR, 8) == 0, "Magic signature _BHRfS_M mismatch");
    TEST_ASSERT(sb.total_bytes == sizeBytes, "Total bytes mismatch");
    TEST_ASSERT(sb.sectorsize == 4096, "Sector size mismatch");
    TEST_ASSERT(sb.nodesize == 16384, "Node size mismatch");

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Superblock magic _BHRfS_M and on-disk geometry verified\n";
    return true;
}

bool Test_Format_And_Mount() {
    std::cout << "[*] Running Test_Format_And_Mount...\n";
    std::string imgPath = "test_mount.img";
    uint64_t sizeBytes = 32 * 1024 * 1024;

    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);
    TEST_ASSERT(fs.format(sizeBytes, 4096, 16384, "TitanDrive"), "Format failed");
    TEST_ASSERT(fs.getLabel() == "TitanDrive", "Label mismatch");

    // Remount
    BtrfsFileSystem fs2(dev);
    TEST_ASSERT(fs2.mount(), "Mount failed");
    TEST_ASSERT(fs2.getLabel() == "TitanDrive", "Remount label mismatch");
    TEST_ASSERT(fs2.getCurrentSubvolumeId() == BTRFS_FS_TREE_OBJECTID, "Default subvolume should be 5");

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Format and remount roundtrip verified\n";
    return true;
}

bool Test_Subvolume_Creation_And_Listing() {
    std::cout << "[*] Running Test_Subvolume_Creation_And_Listing...\n";
    std::string imgPath = "test_subvol.img";
    uint64_t sizeBytes = 32 * 1024 * 1024;

    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);
    fs.format(sizeBytes, 4096, 16384, "SubvolTest");

    uint64_t homeId = 0, varId = 0;
    TEST_ASSERT(fs.createSubvolume("@home", BTRFS_FS_TREE_OBJECTID, &homeId), "Failed to create @home");
    TEST_ASSERT(fs.createSubvolume("@var", BTRFS_FS_TREE_OBJECTID, &varId), "Failed to create @var");
    TEST_ASSERT(homeId != varId && homeId >= 256, "Subvolume ID allocation failed");

    std::vector<BtrfsSubvolumeInfo> subvols;
    TEST_ASSERT(fs.listSubvolumes(subvols), "Failed to list subvolumes");
    TEST_ASSERT(subvols.size() == 3, "Expected 3 subvolumes (@, @home, @var)");

    bool foundHome = false, foundVar = false, foundRoot = false;
    for (const auto& s : subvols) {
        if (s.name == "@") foundRoot = true;
        if (s.name == "@home") foundHome = true;
        if (s.name == "@var") foundVar = true;
    }
    TEST_ASSERT(foundRoot && foundHome && foundVar, "Missing subvolume in listing");

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Subvolume hierarchy and metadata listing verified\n";
    return true;
}

bool Test_Snapshot_Creation_Instant_CoW() {
    std::cout << "[*] Running Test_Snapshot_Creation_Instant_CoW...\n";
    std::string imgPath = "test_snap.img";
    uint64_t sizeBytes = 32 * 1024 * 1024;

    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);
    fs.format(sizeBytes, 4096, 16384, "SnapTest");

    uint64_t homeId = 0;
    fs.createSubvolume("@home", BTRFS_FS_TREE_OBJECTID, &homeId);
    fs.setCurrentSubvolume(homeId);

    // Create file inside @home
    fs.createFile("/profile.txt");
    std::string initialData = "User profile configuration v1.0";
    std::vector<uint8_t> inBuf(initialData.begin(), initialData.end());
    size_t written = 0;
    fs.writeFile("/profile.txt", 0, inBuf, written);

    // Snapshot @home to @home_snap1
    uint64_t snapId = 0;
    TEST_ASSERT(fs.createSnapshot(homeId, "@home_snap1", &snapId), "Snapshot creation failed");
    TEST_ASSERT(snapId > homeId, "Snapshot ID invalid");

    // Modify file in original @home
    std::string modifiedData = "User profile configuration MODIFIED v2.0";
    std::vector<uint8_t> modBuf(modifiedData.begin(), modifiedData.end());
    fs.writeFile("/profile.txt", 0, modBuf, written);

    // Verify snapshot still has original data
    fs.setCurrentSubvolume(snapId);
    std::vector<uint8_t> readBuf;
    size_t bytesRead = 0;
    TEST_ASSERT(fs.readFile("/profile.txt", 0, 1024, readBuf, bytesRead), "Failed to read file from snapshot");
    std::string snapData(readBuf.begin(), readBuf.end());
    TEST_ASSERT(snapData == initialData, "Snapshot data changed! Copy-on-Write isolation failed");

    // Verify source has modified data
    fs.setCurrentSubvolume(homeId);
    readBuf.clear();
    fs.readFile("/profile.txt", 0, 1024, readBuf, bytesRead);
    std::string curData(readBuf.begin(), readBuf.end());
    TEST_ASSERT(curData == modifiedData, "Source data was not modified correctly");

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Instant Copy-on-Write snapshot isolation verified\n";
    return true;
}

bool Test_File_IO_Lifecycle() {
    std::cout << "[*] Running Test_File_IO_Lifecycle...\n";
    std::string imgPath = "test_io.img";
    uint64_t sizeBytes = 32 * 1024 * 1024;

    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);
    fs.format(sizeBytes, 4096, 16384, "IOTest");

    TEST_ASSERT(fs.createFile("/notes.txt"), "Create file failed");

    std::string text = "TitanBtrfs High-Performance Storage Engine";
    std::vector<uint8_t> writeData(text.begin(), text.end());
    size_t written = 0;
    TEST_ASSERT(fs.writeFile("/notes.txt", 0, writeData, written), "Write failed");
    TEST_ASSERT(written == text.size(), "Write size mismatch");

    BtrfsFileInfo info{};
    TEST_ASSERT(fs.getFileInfo("/notes.txt", info), "GetFileInfo failed");
    TEST_ASSERT(info.size == text.size(), "File size mismatch");
    TEST_ASSERT(!info.isDirectory, "Should not be directory");

    std::vector<uint8_t> readData;
    size_t readCount = 0;
    TEST_ASSERT(fs.readFile("/notes.txt", 0, 1024, readData, readCount), "Read failed");
    TEST_ASSERT(readCount == text.size(), "Read count mismatch");
    TEST_ASSERT(std::string(readData.begin(), readData.end()) == text, "Data mismatch");

    // Truncate
    TEST_ASSERT(fs.truncateFile("/notes.txt", 5), "Truncate failed");
    fs.getFileInfo("/notes.txt", info);
    TEST_ASSERT(info.size == 5, "Truncated size mismatch");

    // Delete
    TEST_ASSERT(fs.deleteFile("/notes.txt"), "Delete failed");
    TEST_ASSERT(!fs.getFileInfo("/notes.txt", info), "File should no longer exist");

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] File create, write, read, truncate, and delete verified\n";
    return true;
}

bool Test_Directory_Lifecycle() {
    std::cout << "[*] Running Test_Directory_Lifecycle...\n";
    std::string imgPath = "test_dir.img";
    uint64_t sizeBytes = 32 * 1024 * 1024;

    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);
    fs.format(sizeBytes, 4096, 16384, "DirTest");

    TEST_ASSERT(fs.createDirectory("/docs"), "Create directory /docs failed");
    TEST_ASSERT(fs.createDirectory("/docs/projects"), "Create directory /docs/projects failed");
    TEST_ASSERT(fs.createFile("/docs/projects/spec.md"), "Create /docs/projects/spec.md failed");

    std::vector<BtrfsDirEntry> entries;
    TEST_ASSERT(fs.listDirectory("/docs", entries), "List /docs failed");
    TEST_ASSERT(entries.size() == 1 && entries[0].name == "projects", "List /docs contents mismatch");

    entries.clear();
    TEST_ASSERT(fs.listDirectory("/docs/projects", entries), "List /docs/projects failed");
    TEST_ASSERT(entries.size() == 1 && entries[0].name == "spec.md", "List /docs/projects contents mismatch");

    // Rename
    TEST_ASSERT(fs.renamePath("/docs/projects/spec.md", "/docs/projects/readme.md"), "Rename failed");
    entries.clear();
    fs.listDirectory("/docs/projects", entries);
    TEST_ASSERT(entries.size() == 1 && entries[0].name == "readme.md", "Renamed file not found");

    // Directory deletion
    TEST_ASSERT(!fs.removeDirectory("/docs/projects"), "Should not delete non-empty directory");
    fs.deleteFile("/docs/projects/readme.md");
    TEST_ASSERT(fs.removeDirectory("/docs/projects"), "Should delete empty directory");

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Directory hierarchy, listing, rename, and cleanup verified\n";
    return true;
}

bool Test_Scrubbing_And_Self_Healing() {
    std::cout << "[*] Running Test_Scrubbing_And_Self_Healing...\n";
    std::string imgPath = "test_scrub.img";
    uint64_t sizeBytes = 32 * 1024 * 1024;

    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);
    fs.format(sizeBytes, 4096, 16384, "ScrubTest");

    BtrfsScrubReport report{};
    TEST_ASSERT(fs.scrub(report), "Clean volume should pass scrub");
    TEST_ASSERT(report.superblockValid && report.treeRootsValid, "Roots should be valid");
    TEST_ASSERT(report.checksumErrors == 0, "Zero errors expected");

    // Inject deliberate corruption in superblock checksum
    fs.corruptSuperblockForTesting();

    BtrfsScrubReport badReport{};
    TEST_ASSERT(!fs.scrub(badReport), "Corrupted volume should fail scrub");
    TEST_ASSERT(badReport.checksumErrors > 0, "Checksum errors should be detected");
    TEST_ASSERT(!badReport.superblockValid, "Superblock should be marked invalid");

    // Execute Self-Healing Repair
    BtrfsScrubReport repReport{};
    TEST_ASSERT(fs.repair(repReport), "Repair should succeed");
    TEST_ASSERT(repReport.tornWritesFixed > 0, "Should have fixed torn writes");

    // Re-scrub to confirm clean status
    BtrfsScrubReport finalReport{};
    TEST_ASSERT(fs.scrub(finalReport), "Post-repair volume must pass scrub cleanly");
    TEST_ASSERT(finalReport.checksumErrors == 0, "Post-repair checksum errors must be 0");

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Scrubbing, bit-rot detection, and automated repair verified\n";
    return true;
}

bool Test_Compression_LZ4_And_RLE() {
    std::cout << "[*] Running Test_Compression_LZ4_And_RLE...\n";

    // 1. RLE Uniform Buffer
    std::vector<uint8_t> zeros(65536, 0);
    std::vector<uint8_t> rleComp;
    size_t rleSz = CompressionEngine::CompressRLE(zeros, rleComp);
    TEST_ASSERT(rleSz == 9, "All-zero RLE block should compress to 9 bytes");

    std::vector<uint8_t> rleDecomp(65536, 0xFF);
    TEST_ASSERT(CompressionEngine::DecompressRLE(rleComp, rleDecomp), "RLE decompression failed");
    TEST_ASSERT(rleDecomp == zeros, "RLE data mismatch");

    // 2. LZ4 Compression
    std::string text = "Btrfs B-Tree File System Copy-on-Write Subvolumes Snapshots CRC32C Extent Trees ";
    std::string repeated;
    for (int i = 0; i < 50; ++i) repeated += text;

    std::vector<uint8_t> raw(repeated.begin(), repeated.end());
    std::vector<uint8_t> lz4Comp;
    size_t lz4Sz = CompressionEngine::CompressLZ4(raw, lz4Comp);
    TEST_ASSERT(lz4Sz > 0 && lz4Sz < raw.size(), "LZ4 compression failed to reduce size");

    std::vector<uint8_t> lz4Decomp(raw.size());
    TEST_ASSERT(CompressionEngine::DecompressLZ4(lz4Comp, lz4Decomp), "LZ4 decompression failed");
    TEST_ASSERT(lz4Decomp == raw, "LZ4 decompressed data mismatch");

    std::cout << "    [PASS] Clean-room LZ4 and RLE compression verified\n";
    return true;
}

bool Test_Hardening_Regressions() {
    std::cout << "[*] Running Test_Hardening_Regressions...\n";

    // 1. Real 4096-byte Linux-compatible BtrfsSuperBlock layout
    static_assert(sizeof(BtrfsSuperBlock) == 4096, "BtrfsSuperBlock must be 4096 bytes");
    static_assert(offsetof(BtrfsSuperBlock, magic) == 0x40, "BtrfsSuperBlock::magic must be at 0x40");

    // 2. LZ4 tiny inputs (< 12B) & bad offset rejection
    for (size_t sz = 0; sz <= 16; ++sz) {
        std::vector<uint8_t> raw(sz);
        for (size_t i = 0; i < sz; ++i) raw[i] = static_cast<uint8_t>(0x41 + i);
        std::vector<uint8_t> comp;
        CompressionEngine::CompressLZ4(raw, comp);
        std::vector<uint8_t> decomp(sz, 0xCC);
        TEST_ASSERT(CompressionEngine::DecompressLZ4(comp, decomp), "LZ4 tiny roundtrip failed");
        TEST_ASSERT(decomp == raw, "LZ4 tiny payload mismatch");
    }
    std::vector<uint8_t> badOff = { 0x10, 0x55, 0x00, 0x00 };
    std::vector<uint8_t> out(16, 0);
    TEST_ASSERT(!CompressionEngine::DecompressLZ4(badOff, out), "Zero offset must be rejected");
    std::vector<uint8_t> overOff = { 0x10, 0x55, 0x40, 0x00 };
    TEST_ASSERT(!CompressionEngine::DecompressLZ4(overOff, out), "Out-of-bounds offset must be rejected");

    // 3. Superblock validation (power-of-2, csum_type == 0, non-zero) + repair() MUST NOT stamp corrupt bytes
    std::string imgPath = "test_hardening_btrfs.img";
    uint64_t sizeBytes = 32 * 1024 * 1024;
    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);
    TEST_ASSERT(!fs.format(sizeBytes, 0, 16384, "Bad"), "Zero sectorSize must be rejected");
    TEST_ASSERT(!fs.format(sizeBytes, 3000, 16384, "Bad"), "Non-power-of-2 sectorSize must be rejected");
    TEST_ASSERT(fs.format(sizeBytes, 4096, 16384, "HardenedBtrfs"), "Valid format must succeed");

    // Verify 4064-byte CRC32C covers full [0x20..0x1000]
    BtrfsSuperBlock diskSb{};
    TEST_ASSERT(dev->read(BTRFS_SUPER_INFO_OFFSET, &diskSb, sizeof(diskSb)), "Read primary SB failed");
    uint32_t expectedCrc = Crc32c::Calculate(reinterpret_cast<const uint8_t*>(&diskSb) + 0x20, 4064);
    uint32_t storedCrc = 0;
    std::memcpy(&storedCrc, diskSb.csum, sizeof(uint32_t));
    TEST_ASSERT(expectedCrc == storedCrc, "Superblock CRC32C must cover full 4064 bytes [0x20..0x1000]");

    // Subvolume self-loop regression: /@sub1/@sub1 must NOT resolve to root inode 256!
    uint64_t subId = 0;
    TEST_ASSERT(fs.createSubvolume("@sub1", BTRFS_FS_TREE_OBJECTID, &subId), "createSubvolume failed");
    BtrfsFileInfo subInfo{};
    TEST_ASSERT(fs.getFileInfo("/@sub1", subInfo), "/@sub1 must exist");
    TEST_ASSERT(subInfo.inodeNumber != BTRFS_FIRST_FREE_OBJECTID, "Subvolume entry must NOT alias root inode 256");
    TEST_ASSERT(!fs.getFileInfo("/@sub1/@sub1", subInfo), "Subvolume self-loop /@sub1/@sub1 must NOT exist");

    // Rename collision, self-rename, subtree-cycle, and writeFile overflow
    TEST_ASSERT(fs.createDirectory("/a"), "mkdir /a failed");
    TEST_ASSERT(fs.createDirectory("/a/b"), "mkdir /a/b failed");
    TEST_ASSERT(fs.createFile("/f1"), "create /f1 failed");
    TEST_ASSERT(fs.createFile("/f2"), "create /f2 failed");
    TEST_ASSERT(fs.renamePath("/f1", "/f1"), "Self-rename must succeed as no-op");
    TEST_ASSERT(!fs.renamePath("/f1", "/f2", false), "Collision rename without replace must fail");
    TEST_ASSERT(!fs.renamePath("/a", "/a/b/sub"), "Moving directory into its own subtree must fail");
    size_t written = 0;
    std::vector<uint8_t> oneByte = { 0x42 };
    TEST_ASSERT(!fs.writeFile("/f1", UINT64_MAX - 1, oneByte, written), "writeFile overflow must fail");

    // Unmounted / non-existent subvolume must NOT throw std::out_of_range
    BtrfsFileSystem unmountedFs(dev);
    BtrfsFileInfo dummyInfo{};
    TEST_ASSERT(!unmountedFs.getFileInfo("/anything", dummyInfo), "Unmounted getFileInfo must return false, not throw");

    // Corrupt BOTH primary and backup superblocks -> repair() MUST fail cleanly (NOT stamp CRC on garbage!)
    std::vector<uint8_t> garbage(4096, 0xAA);
    TEST_ASSERT(dev->write(BTRFS_SUPER_INFO_OFFSET, garbage.data(), garbage.size()), "Write garbage primary failed");
    TEST_ASSERT(dev->write(BTRFS_SUPER_BACKUP_SMALL_OFF, garbage.data(), garbage.size()), "Write garbage backup failed");
    BtrfsScrubReport unrecoverable{};
    TEST_ASSERT(!fs.repair(unrecoverable), "repair() MUST fail when both primary and backup are corrupt");
    BtrfsFileSystem badMount(dev);
    TEST_ASSERT(!badMount.mount(), "Corrupt disk must still fail mount after failed repair");

    // IPC over-1MiB payload cap & Win32 OVERLAPPED roundtrip
    IpcServer srv;
    TEST_ASSERT(srv.start([](uint32_t cmd, const std::string& req, std::string& resp) -> int {
        if (cmd == IpcCmdPing) { resp = "OK:" + req; return 0; }
        return -1;
    }), "IPC start failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    std::string ipcResp;
    TEST_ASSERT(IpcClient::send(IpcCmdPing, "hello", ipcResp) == 0 && ipcResp == "OK:hello", "IPC ping roundtrip failed");
    std::string huge(MAX_IPC_PAYLOAD_SIZE + 8, 'Z');
    TEST_ASSERT(IpcClient::send(IpcCmdPing, huge, ipcResp) < 0, "IPC >1MiB request must be rejected");
    srv.stop();

#ifdef _WIN32
    // WinFsp 2.1 ABI layout checks + CbReadDirectory accumulator & CbRead EOF & CbWrite ConstrainedIo
    static_assert(offsetof(_FSP_FILE_SYSTEM, UserContext) == 8);
    static_assert(offsetof(FSP_FSCTL_VOLUME_PARAMS, FileSystemName) == 424);
    static_assert(sizeof(FSP_FSCTL_VOLUME_PARAMS) == 504);
    static_assert(offsetof(FSP_FSCTL_DIR_INFO, FileInfo) == 8);
    static_assert(offsetof(FSP_FSCTL_DIR_INFO, FileNameBuf) == 104);
    static_assert(sizeof(FSP_FILE_SYSTEM_INTERFACE) == 64 * sizeof(void*));

    TEST_ASSERT(fs.format(sizeBytes, 4096, 16384, "BridgeTest"), "Reformat for bridge test failed");
    TEST_ASSERT(fs.createFile("/alpha.txt"), "create alpha.txt failed");
    std::vector<uint8_t> helloData = {'H', 'e', 'l', 'l', 'o'};
    TEST_ASSERT(fs.writeFile("/alpha.txt", 0, helloData, written), "write alpha.txt failed");

    WinFspMountSession sess;
    auto fsPtr = std::make_shared<BtrfsFileSystem>(dev);
    TEST_ASSERT(fsPtr->mount(), "mount fsPtr failed");
    TEST_ASSERT(fsPtr->createFile("/alpha.txt"), "create on fsPtr failed");
    TEST_ASSERT(fsPtr->writeFile("/alpha.txt", 0, helloData, written), "write on fsPtr failed");
    sess.setFileSystemForTesting(fsPtr, L"BridgeTest");

    FSP_FILE_SYSTEM fakeFs{};
    fakeFs.UserContext = &sess;
    BtrfsFileContext dirCtx{};
    dirCtx.path = "/";
    dirCtx.isDirectory = true;

    std::vector<uint8_t> enumBuf(4096, 0);
    ULONG xfer = 0;
    auto mockAddDirInfo = [](FSP_FSCTL_DIR_INFO* di, PVOID buf, ULONG len, PULONG pXfer) -> BOOLEAN {
        if (!di) return TRUE;
        if (*pXfer + di->Size > len) return FALSE;
        std::memcpy(static_cast<uint8_t*>(buf) + *pXfer, di, di->Size);
        *pXfer += di->Size;
        return TRUE;
    };
    TEST_ASSERT(WinFspMountSession::ReadDirectoryImpl(&sess, &dirCtx, nullptr, enumBuf.data(),
                static_cast<ULONG>(enumBuf.size()), &xfer, mockAddDirInfo) == STATUS_SUCCESS,
                "CbReadDirectory must succeed");
    TEST_ASSERT(xfer > 0, "CbReadDirectory must accumulate totalTransferred > 0");

    // Verify CbRead returns STATUS_END_OF_FILE at EOF & CbWrite handles ConstrainedIo
    BtrfsFileContext fileCtx{};
    fileCtx.path = "/alpha.txt";
    fileCtx.isDirectory = false;
    char rbuf[16]{};
    ULONG readXfer = 0;
    TEST_ASSERT(WinFspMountSession::CbRead(&fakeFs, &fileCtx, rbuf, 5, 10, &readXfer) == STATUS_END_OF_FILE,
                "CbRead at EOF must return STATUS_END_OF_FILE");

    char wbuf[] = "WORLD!";
    ULONG writeXfer = 0;
    FSP_FSCTL_FILE_INFO fi{};
    TEST_ASSERT(WinFspMountSession::CbWrite(&fakeFs, &fileCtx, wbuf, 3, 6, FALSE, TRUE, &writeXfer, &fi) == STATUS_SUCCESS,
                "ConstrainedIo CbWrite must succeed");
    TEST_ASSERT(writeXfer == 2 && fi.FileSize == 5, "ConstrainedIo must not extend file");
#endif

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] All TitanBtrfs hardening regressions verified\n";
    return true;
}

int main() {
    std::cout << "========================================================\n";
    std::cout << "TitanBtrfs Clean-Room Verification Suite                \n";
    std::cout << "========================================================\n";

    if (!Test_CRC32C_Castagnoli()) return 1;
    if (!Test_Superblock_Validation_And_Magic()) return 1;
    if (!Test_Format_And_Mount()) return 1;
    if (!Test_Subvolume_Creation_And_Listing()) return 1;
    if (!Test_Snapshot_Creation_Instant_CoW()) return 1;
    if (!Test_File_IO_Lifecycle()) return 1;
    if (!Test_Directory_Lifecycle()) return 1;
    if (!Test_Scrubbing_And_Self_Healing()) return 1;
    if (!Test_Compression_LZ4_And_RLE()) return 1;
    if (!Test_Hardening_Regressions()) return 1;

    std::cout << "========================================================\n";
    std::cout << "[+] All TitanBtrfs unit tests passed successfully (100% Green)\n";
    std::cout << "========================================================\n";
    return 0;
}
