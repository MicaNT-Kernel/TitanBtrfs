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
    BtrfsFileInfo hydratedAlpha{};
    TEST_ASSERT(fsPtr->getFileInfo("/alpha.txt", hydratedAlpha) && hydratedAlpha.size == 5,
                "/alpha.txt must be hydrated from disk on mount()");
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

bool Test_Cold_Remount_Persistence() {
    std::cout << "[*] Running Test_Cold_Remount_Persistence...\n";
    const std::string imgPath = "test_cold_remount.img";
    const uint64_t sizeBytes = 32ULL * 1024ULL * 1024ULL;
    std::filesystem::remove(imgPath);

    // Expected payloads
    const std::string inlineText = "Small inline Btrfs extent stored directly inside the CRC32C-protected FS tree leaf.";
    const std::string movedText = "Moved across directories and persisted across cold remount.";
    const std::string workCfgV1 = "mode=release\nthreads=4\n";
    const std::string workCfgV2 = "mode=debug\nthreads=16\nverbose=1\n";

    std::vector<uint8_t> largePayload(80000);
    for (size_t i = 0; i < largePayload.size(); ++i) {
        largePayload[i] = static_cast<uint8_t>((i * 131U + 17U) & 0xFFU);
    }

    // Overwrite region straddling the 32 KiB extent boundary [32000 .. 34048)
    std::vector<uint8_t> overwriteChunk(2048);
    for (size_t i = 0; i < overwriteChunk.size(); ++i) {
        overwriteChunk[i] = static_cast<uint8_t>(0xA5U ^ (i & 0xFFU));
    }
    std::vector<uint8_t> expectedLarge = largePayload;
    std::memcpy(expectedLarge.data() + 32000, overwriteChunk.data(), overwriteChunk.size());

    std::vector<uint8_t> truncOrig(40960);
    for (size_t i = 0; i < truncOrig.size(); ++i) {
        truncOrig[i] = static_cast<uint8_t>((i * 29U + 3U) & 0xFFU);
    }
    std::vector<uint8_t> expectedTrunc(truncOrig.begin(), truncOrig.begin() + 1000);

    std::vector<uint8_t> workBlobV1(49152);
    for (size_t i = 0; i < workBlobV1.size(); ++i) {
        workBlobV1[i] = static_cast<uint8_t>((i * 73U + 5U) & 0xFFU);
    }
    std::vector<uint8_t> workBlobPatch(4096, 0x5C);
    std::vector<uint8_t> workBlobV2 = workBlobV1;
    std::memcpy(workBlobV2.data() + 4096, workBlobPatch.data(), workBlobPatch.size());

    constexpr int kManyFileCount = 85;
    uint64_t workId = 0;
    uint64_t snapId = 0;

    // Session 1: Format and populate rich filesystem state
    {
        auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
        BtrfsFileSystem fs(dev);
        TEST_ASSERT(fs.format(sizeBytes, 4096, 16384, "PersistBtrfs"), "Format failed");

        // Nested directories
        TEST_ASSERT(fs.createDirectory("/projects"), "mkdir /projects failed");
        TEST_ASSERT(fs.createDirectory("/projects/2026"), "mkdir /projects/2026 failed");
        TEST_ASSERT(fs.createDirectory("/projects/2026/docs"), "mkdir /projects/2026/docs failed");
        TEST_ASSERT(fs.createDirectory("/archive"), "mkdir /archive failed");
        TEST_ASSERT(fs.createDirectory("/projects/many"), "mkdir /projects/many failed");

        // Small inline file
        size_t written = 0;
        TEST_ASSERT(fs.createFile("/projects/2026/docs/readme.txt"), "create readme.txt failed");
        std::vector<uint8_t> inBuf(inlineText.begin(), inlineText.end());
        TEST_ASSERT(fs.writeFile("/projects/2026/docs/readme.txt", 0, inBuf, written) && written == inBuf.size(),
                    "write inline file failed");

        // Large multi-block file (>32 KiB) + boundary-straddling partial overwrite
        TEST_ASSERT(fs.createFile("/projects/2026/payload.bin"), "create payload.bin failed");
        TEST_ASSERT(fs.writeFile("/projects/2026/payload.bin", 0, largePayload, written) && written == largePayload.size(),
                    "write large file failed");
        TEST_ASSERT(fs.writeFile("/projects/2026/payload.bin", 32000, overwriteChunk, written) && written == overwriteChunk.size(),
                    "overwrite large file failed");

        // Rename across directories
        TEST_ASSERT(fs.createFile("/projects/temp_old.txt"), "create temp_old.txt failed");
        std::vector<uint8_t> movedBuf(movedText.begin(), movedText.end());
        TEST_ASSERT(fs.writeFile("/projects/temp_old.txt", 0, movedBuf, written), "write temp_old.txt failed");
        TEST_ASSERT(fs.renamePath("/projects/temp_old.txt", "/archive/moved_final.txt"), "rename across dirs failed");

        // Delete a disk-backed file
        TEST_ASSERT(fs.createFile("/projects/delete_me.bin"), "create delete_me.bin failed");
        TEST_ASSERT(fs.writeFile("/projects/delete_me.bin", 0, truncOrig, written), "write delete_me.bin failed");
        TEST_ASSERT(fs.deleteFile("/projects/delete_me.bin"), "delete delete_me.bin failed");

        // Truncate a disk-backed file down to inline size
        TEST_ASSERT(fs.createFile("/projects/trunc_me.bin"), "create trunc_me.bin failed");
        TEST_ASSERT(fs.writeFile("/projects/trunc_me.bin", 0, truncOrig, written), "write trunc_me.bin failed");
        TEST_ASSERT(fs.truncateFile("/projects/trunc_me.bin", 1000), "truncate trunc_me.bin failed");

        // Populate enough items to trigger a genuine multi-leaf interior B-tree (level >= 1)
        for (int i = 0; i < kManyFileCount; ++i) {
            std::string p = "/projects/many/item_" + std::to_string(i) + ".dat";
            TEST_ASSERT(fs.createFile(p), "create multi-leaf file failed");
            std::string body = "multi-leaf-entry-" + std::to_string(i) + "-payload-verified";
            std::vector<uint8_t> bodyBuf(body.begin(), body.end());
            TEST_ASSERT(fs.writeFile(p, 0, bodyBuf, written) && written == bodyBuf.size(), "write multi-leaf file failed");
        }

        // Subvolume + CoW Snapshot + post-snapshot mutation
        TEST_ASSERT(fs.createSubvolume("@work", BTRFS_FS_TREE_OBJECTID, &workId), "createSubvolume @work failed");
        TEST_ASSERT(fs.setCurrentSubvolume(workId), "setCurrentSubvolume @work failed");
        TEST_ASSERT(fs.createDirectory("/src"), "mkdir /src in @work failed");
        TEST_ASSERT(fs.createFile("/src/config.ini"), "create /src/config.ini failed");
        std::vector<uint8_t> cfg1(workCfgV1.begin(), workCfgV1.end());
        TEST_ASSERT(fs.writeFile("/src/config.ini", 0, cfg1, written), "write config v1 failed");
        TEST_ASSERT(fs.createFile("/src/blob.dat"), "create /src/blob.dat failed");
        TEST_ASSERT(fs.writeFile("/src/blob.dat", 0, workBlobV1, written), "write blob v1 failed");

        TEST_ASSERT(fs.createSnapshot(workId, "@work_snap1", &snapId), "createSnapshot @work_snap1 failed");

        // Mutate @work after snapshot (CoW must leave @work_snap1 untouched on disk!)
        std::vector<uint8_t> cfg2(workCfgV2.begin(), workCfgV2.end());
        TEST_ASSERT(fs.truncateFile("/src/config.ini", 0), "truncate config failed");
        TEST_ASSERT(fs.writeFile("/src/config.ini", 0, cfg2, written), "write config v2 failed");
        TEST_ASSERT(fs.writeFile("/src/blob.dat", 4096, workBlobPatch, written), "patch blob v2 failed");

        dev->close();
    }

    // Session 2: Brand-new FileBlockDevice + BtrfsFileSystem cold remount from disk
    {
        auto dev = std::make_shared<FileBlockDevice>(imgPath, 0);
        BtrfsFileSystem fs(dev);
        TEST_ASSERT(fs.mount(), "Cold remount failed");
        TEST_ASSERT(fs.getLabel() == "PersistBtrfs", "Remounted label mismatch");
        TEST_ASSERT(fs.getGeneration() > 1, "Generation should advance on disk");
        TEST_ASSERT(fs.getBytesUsed() > 80000, "Bytes used should reflect persisted metadata + extents");

        // Full on-disk scrub must pass 100%
        BtrfsScrubReport scrubReport{};
        TEST_ASSERT(fs.scrub(scrubReport), "Cold-remounted volume must pass full on-disk scrub");
        TEST_ASSERT(scrubReport.superblockValid && scrubReport.treeRootsValid && scrubReport.checksumErrors == 0,
                    "Scrub report must show zero errors");
        TEST_ASSERT(scrubReport.totalBlocksScanned >= 20, "Scrub must scan superblocks, tree nodes, and data sectors");

        // Verify subvolumes & snapshot metadata hydrated from Root Tree
        std::vector<BtrfsSubvolumeInfo> subvols;
        TEST_ASSERT(fs.listSubvolumes(subvols) && subvols.size() == 3, "Expected 3 persisted subvolumes");
        bool sawRoot = false, sawWork = false, sawSnap = false;
        for (const auto& s : subvols) {
            if (s.id == BTRFS_FS_TREE_OBJECTID && s.name == "@" && !s.is_snapshot) sawRoot = true;
            if (s.id == workId && s.name == "@work" && !s.is_snapshot) sawWork = true;
            if (s.id == snapId && s.name == "@work_snap1" && s.is_snapshot && s.parent_id == workId) sawSnap = true;
        }
        TEST_ASSERT(sawRoot && sawWork && sawSnap, "Persisted subvolume/snapshot hierarchy mismatch");

        // Verify default subvolume (@) directories, files, renames, deletes, truncates, and exact bytes
        TEST_ASSERT(fs.setCurrentSubvolume(BTRFS_FS_TREE_OBJECTID), "Switch to @ failed");

        BtrfsFileInfo info{};
        TEST_ASSERT(fs.getFileInfo("/projects/2026/docs", info) && info.isDirectory, "Nested dir missing after remount");
        TEST_ASSERT(!fs.getFileInfo("/projects/delete_me.bin", info), "Deleted file resurrected after remount!");
        TEST_ASSERT(!fs.getFileInfo("/projects/temp_old.txt", info), "Old renamed path resurrected after remount!");

        std::vector<uint8_t> readBuf;
        size_t bytesRead = 0;
        TEST_ASSERT(fs.readFile("/projects/2026/docs/readme.txt", 0, 4096, readBuf, bytesRead), "Read inline file failed");
        TEST_ASSERT(std::string(readBuf.begin(), readBuf.end()) == inlineText, "Inline file bytes mismatch");

        TEST_ASSERT(fs.readFile("/archive/moved_final.txt", 0, 4096, readBuf, bytesRead), "Read renamed file failed");
        TEST_ASSERT(std::string(readBuf.begin(), readBuf.end()) == movedText, "Renamed file bytes mismatch");

        TEST_ASSERT(fs.readFile("/projects/trunc_me.bin", 0, 4096, readBuf, bytesRead), "Read truncated file failed");
        TEST_ASSERT(bytesRead == expectedTrunc.size() && readBuf == expectedTrunc, "Truncated file bytes mismatch");

        TEST_ASSERT(fs.readFile("/projects/2026/payload.bin", 0, expectedLarge.size() + 1024, readBuf, bytesRead),
                    "Read 80 KiB multi-block file failed");
        TEST_ASSERT(bytesRead == expectedLarge.size() && readBuf == expectedLarge,
                    "80 KiB multi-block file bytes mismatch after cold remount");

        // Verify multi-leaf interior B-tree (level >= 1) was genuinely written for @ on disk
        {
            BtrfsSuperBlock diskSb{};
            TEST_ASSERT(dev->read(BTRFS_SUPER_INFO_OFFSET, &diskSb, sizeof(diskSb)), "Read disk SB failed");
            std::vector<uint8_t> rootBuf(diskSb.nodesize);
            TEST_ASSERT(dev->read(diskSb.root, rootBuf.data(), rootBuf.size()), "Read Root Tree node failed");
            TEST_ASSERT(BtrfsFileSystem::verifyNodeChecksum(rootBuf.data(), diskSb.nodesize), "Root Tree CRC32C failed");
            BtrfsHeader rh{};
            std::memcpy(&rh, rootBuf.data(), sizeof(rh));
            uint8_t fsTreeLevel = 0;
            for (uint32_t i = 0; i < rh.nritems; ++i) {
                BtrfsItem it{};
                std::memcpy(&it, rootBuf.data() + sizeof(BtrfsHeader) + static_cast<size_t>(i) * sizeof(BtrfsItem), sizeof(it));
                if (it.key.objectid == BTRFS_FS_TREE_OBJECTID && it.key.type == BTRFS_ROOT_ITEM_KEY) {
                    BtrfsRootItem ri{};
                    std::memcpy(&ri, rootBuf.data() + sizeof(BtrfsHeader) + it.offset, sizeof(ri));
                    fsTreeLevel = ri.level;
                    break;
                }
            }
            TEST_ASSERT(fsTreeLevel >= 1, "Expected multi-leaf interior B-tree (level >= 1) for 85+ items");
        }

        // Verify all 85 multi-leaf files reloaded cleanly
        std::vector<BtrfsDirEntry> manyEntries;
        TEST_ASSERT(fs.listDirectory("/projects/many", manyEntries) && manyEntries.size() == kManyFileCount,
                    "Multi-leaf directory entry count mismatch");
        for (int i = 0; i < kManyFileCount; ++i) {
            std::string p = "/projects/many/item_" + std::to_string(i) + ".dat";
            std::string expectedBody = "multi-leaf-entry-" + std::to_string(i) + "-payload-verified";
            TEST_ASSERT(fs.readFile(p, 0, 512, readBuf, bytesRead), "Read multi-leaf file failed");
            TEST_ASSERT(std::string(readBuf.begin(), readBuf.end()) == expectedBody, "Multi-leaf file payload mismatch");
        }

        // Verify @work_snap1 retains untouched pre-mutation data on disk
        TEST_ASSERT(fs.setCurrentSubvolume(snapId), "Switch to @work_snap1 failed");
        TEST_ASSERT(fs.readFile("/src/config.ini", 0, 4096, readBuf, bytesRead), "Read snapshot config failed");
        TEST_ASSERT(std::string(readBuf.begin(), readBuf.end()) == workCfgV1, "Snapshot config v1 mismatch");
        TEST_ASSERT(fs.readFile("/src/blob.dat", 0, workBlobV1.size() + 512, readBuf, bytesRead), "Read snapshot blob failed");
        TEST_ASSERT(readBuf == workBlobV1, "Snapshot 48 KiB CoW blob mismatch");

        // Verify @work retains modified post-snapshot data on disk
        TEST_ASSERT(fs.setCurrentSubvolume(workId), "Switch to @work failed");
        TEST_ASSERT(fs.readFile("/src/config.ini", 0, 4096, readBuf, bytesRead), "Read @work config failed");
        TEST_ASSERT(std::string(readBuf.begin(), readBuf.end()) == workCfgV2, "@work config v2 mismatch");
        TEST_ASSERT(fs.readFile("/src/blob.dat", 0, workBlobV2.size() + 512, readBuf, bytesRead), "Read @work blob failed");
        TEST_ASSERT(readBuf == workBlobV2, "@work 48 KiB modified blob mismatch");

        // Verify post-remount mutations allocate fresh non-colliding inodes and persist
        TEST_ASSERT(fs.createFile("/src/after_remount.txt"), "Create file after remount failed");
        std::string postText = "Written after cold remount";
        std::vector<uint8_t> postBuf(postText.begin(), postText.end());
        size_t written = 0;
        TEST_ASSERT(fs.writeFile("/src/after_remount.txt", 0, postBuf, written), "Write after remount failed");
        dev->close();
    }

    // Session 3: Verify post-remount write also persisted cleanly
    {
        auto dev = std::make_shared<FileBlockDevice>(imgPath, 0);
        BtrfsFileSystem fs(dev);
        TEST_ASSERT(fs.mount(), "Second cold remount failed");
        TEST_ASSERT(fs.setCurrentSubvolume(workId), "Switch to @work on second remount failed");
        std::vector<uint8_t> readBuf;
        size_t bytesRead = 0;
        TEST_ASSERT(fs.readFile("/src/after_remount.txt", 0, 256, readBuf, bytesRead), "Read post-remount file failed");
        TEST_ASSERT(std::string(readBuf.begin(), readBuf.end()) == "Written after cold remount", "Post-remount data mismatch");
        dev->close();
    }

    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Cold-remount persistence across nested dirs, multi-leaf B-trees, >32 KiB extents, subvols & CoW snapshots verified\n";
    return true;
}

bool Test_Real_OnDisk_CRC32C_BitRot_Detection() {
    std::cout << "[*] Running Test_Real_OnDisk_CRC32C_BitRot_Detection...\n";
    const std::string imgPath = "test_bitrot.img";
    const uint64_t sizeBytes = 32ULL * 1024ULL * 1024ULL;
    std::filesystem::remove(imgPath);

    auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
    BtrfsFileSystem fs(dev);
    TEST_ASSERT(fs.format(sizeBytes, 4096, 16384, "BitRotTest"), "Format failed");

    TEST_ASSERT(fs.createFile("/inline.txt"), "create inline.txt failed");
    std::string inlineMsg = "Inline CRC32C leaf guard";
    size_t written = 0;
    TEST_ASSERT(fs.writeFile("/inline.txt", 0, std::vector<uint8_t>(inlineMsg.begin(), inlineMsg.end()), written),
                "write inline.txt failed");

    TEST_ASSERT(fs.createFile("/bigdata.bin"), "create bigdata.bin failed");
    std::vector<uint8_t> bigData(49152);
    for (size_t i = 0; i < bigData.size(); ++i) {
        bigData[i] = static_cast<uint8_t>((i * 41U + 9U) & 0xFFU);
    }
    TEST_ASSERT(fs.writeFile("/bigdata.bin", 0, bigData, written) && written == bigData.size(),
                "write bigdata.bin failed");

    BtrfsScrubReport cleanReport{};
    TEST_ASSERT(fs.scrub(cleanReport), "Clean volume must pass scrub");
    TEST_ASSERT(cleanReport.checksumErrors == 0 && cleanReport.superblockValid && cleanReport.treeRootsValid,
                "Clean scrub must report 0 errors");

    // Walk raw on-disk Superblock -> Root Tree leaf -> FS Tree leaf -> Regular Data Extent directly on dev!
    BtrfsSuperBlock rawSb{};
    TEST_ASSERT(dev->read(BTRFS_SUPER_INFO_OFFSET, &rawSb, sizeof(rawSb)), "Read raw SB failed");
    TEST_ASSERT(rawSb.root >= BTRFS_DATA_REGION_START && rawSb.root_level == 0, "Expected level-0 Root Tree leaf");

    std::vector<uint8_t> rootLeaf(rawSb.nodesize);
    TEST_ASSERT(dev->read(rawSb.root, rootLeaf.data(), rootLeaf.size()), "Read raw Root Tree leaf failed");
    TEST_ASSERT(BtrfsFileSystem::verifyNodeChecksum(rootLeaf.data(), rawSb.nodesize), "Raw Root Tree CRC32C invalid");

    BtrfsHeader rootHdr{};
    std::memcpy(&rootHdr, rootLeaf.data(), sizeof(rootHdr));
    TEST_ASSERT(rootHdr.owner == BTRFS_ROOT_TREE_OBJECTID && rootHdr.level == 0 && rootHdr.nritems > 0,
                "Raw Root Tree header invalid");

    uint64_t fsLeafBytenr = 0;
    for (uint32_t i = 0; i < rootHdr.nritems; ++i) {
        BtrfsItem item{};
        std::memcpy(&item, rootLeaf.data() + sizeof(BtrfsHeader) + static_cast<size_t>(i) * sizeof(BtrfsItem), sizeof(item));
        if (item.key.objectid == BTRFS_FS_TREE_OBJECTID && item.key.type == BTRFS_ROOT_ITEM_KEY) {
            BtrfsRootItem ri{};
            std::memcpy(&ri, rootLeaf.data() + sizeof(BtrfsHeader) + item.offset, sizeof(ri));
            fsLeafBytenr = ri.bytenr;
            break;
        }
    }
    TEST_ASSERT(fsLeafBytenr >= BTRFS_DATA_REGION_START, "Failed to locate FS Tree leaf bytenr on raw disk");

    std::vector<uint8_t> fsLeaf(rawSb.nodesize);
    TEST_ASSERT(dev->read(fsLeafBytenr, fsLeaf.data(), fsLeaf.size()), "Read raw FS Tree leaf failed");
    TEST_ASSERT(BtrfsFileSystem::verifyNodeChecksum(fsLeaf.data(), rawSb.nodesize), "Raw FS Tree CRC32C invalid");

    BtrfsHeader fsHdr{};
    std::memcpy(&fsHdr, fsLeaf.data(), sizeof(fsHdr));
    TEST_ASSERT(fsHdr.owner == BTRFS_FS_TREE_OBJECTID && fsHdr.level == 0, "Raw FS Tree header invalid");

    uint64_t dataExtentBytenr = 0;
    for (uint32_t i = 0; i < fsHdr.nritems; ++i) {
        BtrfsItem item{};
        std::memcpy(&item, fsLeaf.data() + sizeof(BtrfsHeader) + static_cast<size_t>(i) * sizeof(BtrfsItem), sizeof(item));
        if (item.key.type == BTRFS_EXTENT_DATA_KEY && item.size == sizeof(BtrfsFileExtentItem)) {
            BtrfsFileExtentItem ext{};
            std::memcpy(&ext, fsLeaf.data() + sizeof(BtrfsHeader) + item.offset, sizeof(ext));
            if (ext.type == BTRFS_FILE_EXTENT_REG && ext.disk_bytenr >= BTRFS_DATA_REGION_START) {
                dataExtentBytenr = ext.disk_bytenr;
                break;
            }
        }
    }
    TEST_ASSERT(dataExtentBytenr >= BTRFS_DATA_REGION_START, "Failed to locate regular data extent on raw disk");

    // 1. Flip a single bit inside the persisted regular file data extent on disk
    uint8_t origDataByte = 0;
    TEST_ASSERT(dev->read(dataExtentBytenr + 512, &origDataByte, 1), "Read data byte failed");
    uint8_t flippedDataByte = static_cast<uint8_t>(origDataByte ^ 0x01U);
    TEST_ASSERT(dev->write(dataExtentBytenr + 512, &flippedDataByte, 1), "Inject data bit-rot failed");
    dev->flush();

    BtrfsScrubReport dataRotReport{};
    TEST_ASSERT(!fs.scrub(dataRotReport), "scrub() MUST fail on file data extent bit-rot");
    TEST_ASSERT(dataRotReport.checksumErrors > 0, "scrub() MUST report checksumErrors > 0 for data bit-rot");

    std::vector<uint8_t> readOut;
    size_t readLen = 0;
    TEST_ASSERT(!fs.readFile("/bigdata.bin", 0, bigData.size(), readOut, readLen),
                "readFile() MUST reject corrupted data extent CRC32C");

    // Restore the flipped data byte and confirm scrub + read pass again
    TEST_ASSERT(dev->write(dataExtentBytenr + 512, &origDataByte, 1), "Restore data byte failed");
    dev->flush();
    BtrfsScrubReport restoredReport{};
    TEST_ASSERT(fs.scrub(restoredReport) && restoredReport.checksumErrors == 0, "Restored data must pass scrub");
    TEST_ASSERT(fs.readFile("/bigdata.bin", 0, bigData.size(), readOut, readLen) && readOut == bigData,
                "Restored data must read back identically");

    // 2. Flip a single bit inside the persisted FS Tree B-tree leaf node on disk
    uint8_t origLeafByte = 0;
    const uint64_t corruptLeafOff = fsLeafBytenr + sizeof(BtrfsHeader) + 4;
    TEST_ASSERT(dev->read(corruptLeafOff, &origLeafByte, 1), "Read leaf byte failed");
    uint8_t flippedLeafByte = static_cast<uint8_t>(origLeafByte ^ 0x80U);
    TEST_ASSERT(dev->write(corruptLeafOff, &flippedLeafByte, 1), "Inject B-tree leaf bit-rot failed");
    dev->flush();

    BtrfsScrubReport leafRotReport{};
    TEST_ASSERT(!fs.scrub(leafRotReport), "scrub() MUST fail on B-tree leaf bit-rot");
    TEST_ASSERT(leafRotReport.checksumErrors > 0 && !leafRotReport.treeRootsValid,
                "scrub() MUST report checksumErrors > 0 and treeRootsValid == false for leaf bit-rot");

    BtrfsFileSystem corruptMountFs(dev);
    TEST_ASSERT(!corruptMountFs.mount(), "mount() MUST cleanly reject corrupted B-tree leaf node");

    // 3. Tamper header fsid with freshly recomputed CRC32C -> mount() & scrub() MUST STILL reject mismatched fsid!
    std::vector<uint8_t> spoofedLeaf = fsLeaf;
    spoofedLeaf[offsetof(BtrfsHeader, fsid)] ^= 0xFFU;
    BtrfsFileSystem::stampNodeChecksum(spoofedLeaf.data(), rawSb.nodesize);
    TEST_ASSERT(dev->write(fsLeafBytenr, spoofedLeaf.data(), spoofedLeaf.size()), "Write spoofed fsid leaf failed");
    dev->flush();

    BtrfsScrubReport fsidReport{};
    TEST_ASSERT(!fs.scrub(fsidReport) && fsidReport.checksumErrors > 0 && !fsidReport.treeRootsValid,
                "scrub() MUST reject tree block with mismatched fsid even when CRC32C is re-stamped");
    BtrfsFileSystem spoofMountFs(dev);
    TEST_ASSERT(!spoofMountFs.mount(), "mount() MUST reject tree block with mismatched fsid");

    dev->close();
    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Real on-disk CRC32C bit-rot detection verified for both file data extents and B-tree leaf nodes\n";
    return true;
}

bool Test_Backup_Superblock_Recovery_65MiB() {
    std::cout << "[*] Running Test_Backup_Superblock_Recovery_65MiB...\n";
    const std::string imgPath = "test_backup_65mib.img";
    const uint64_t sizeBytes = 66ULL * 1024ULL * 1024ULL; // 66 MiB (>= 65 MiB)
    std::filesystem::remove(imgPath);

    const std::string manifestText = "Backup superblock recovery manifest v1";
    std::vector<uint8_t> archiveData(49152);
    for (size_t i = 0; i < archiveData.size(); ++i) {
        archiveData[i] = static_cast<uint8_t>((i * 59U + 11U) & 0xFFU);
    }

    uint64_t vaultId = 0;
    uint64_t vaultSnapId = 0;

    // Create volume & persist files + subvolumes + snapshots
    {
        auto dev = std::make_shared<FileBlockDevice>(imgPath, sizeBytes);
        BtrfsFileSystem fs(dev);
        TEST_ASSERT(fs.format(sizeBytes, 4096, 16384, "Backup65MiB"), "Format 66 MiB volume failed");

        TEST_ASSERT(fs.createDirectory("/critical"), "mkdir /critical failed");
        TEST_ASSERT(fs.createFile("/critical/manifest.txt"), "create manifest.txt failed");
        size_t written = 0;
        TEST_ASSERT(fs.writeFile("/critical/manifest.txt", 0,
                                 std::vector<uint8_t>(manifestText.begin(), manifestText.end()), written),
                    "write manifest.txt failed");
        TEST_ASSERT(fs.createFile("/critical/archive.bin"), "create archive.bin failed");
        TEST_ASSERT(fs.writeFile("/critical/archive.bin", 0, archiveData, written) && written == archiveData.size(),
                    "write archive.bin failed");

        TEST_ASSERT(fs.createSubvolume("@vault", BTRFS_FS_TREE_OBJECTID, &vaultId), "createSubvolume @vault failed");
        TEST_ASSERT(fs.setCurrentSubvolume(vaultId), "switch to @vault failed");
        TEST_ASSERT(fs.createFile("/secret.key"), "create /secret.key in @vault failed");
        std::string keyVal = "VAULT-KEY-CRC32C";
        TEST_ASSERT(fs.writeFile("/secret.key", 0, std::vector<uint8_t>(keyVal.begin(), keyVal.end()), written),
                    "write /secret.key failed");
        TEST_ASSERT(fs.createSnapshot(vaultId, "@vault_snap", &vaultSnapId), "createSnapshot @vault_snap failed");

        // Confirm canonical backup superblock is present at 0x4000000 and valid
        BtrfsSuperBlock backupSb{};
        TEST_ASSERT(dev->read(BTRFS_SUPER_BACKUP1_OFFSET, &backupSb, sizeof(backupSb)),
                    "Failed to read backup superblock at 0x4000000");
        TEST_ASSERT(BtrfsFileSystem::validateSuperblockGeometry(backupSb) &&
                    BtrfsFileSystem::verifySuperblockChecksum(backupSb) &&
                    backupSb.bytenr == BTRFS_SUPER_BACKUP1_OFFSET,
                    "Backup superblock at 0x4000000 is not valid");

        // Confirm small-volume mirror at 0x20000 is NOT used on >= 65 MiB device
        BtrfsSuperBlock smallSlot{};
        TEST_ASSERT(dev->read(BTRFS_SUPER_BACKUP_SMALL_OFF, &smallSlot, sizeof(smallSlot)), "Read 0x20000 failed");
        TEST_ASSERT(!BtrfsFileSystem::validateSuperblockGeometry(smallSlot),
                    "0x20000 should not hold a superblock on >= 65 MiB device");

        // Destroy the entire primary superblock at 0x10000
        std::vector<uint8_t> corruptPrimary(sizeof(BtrfsSuperBlock), 0x55);
        TEST_ASSERT(dev->write(BTRFS_SUPER_INFO_OFFSET, corruptPrimary.data(), corruptPrimary.size()),
                    "Failed to corrupt primary superblock");
        dev->flush();

        // Scrub must detect corrupt primary superblock
        BtrfsScrubReport badScrub{};
        TEST_ASSERT(!fs.scrub(badScrub), "scrub() MUST fail when primary superblock at 0x10000 is corrupt");
        TEST_ASSERT(!badScrub.superblockValid && badScrub.checksumErrors > 0,
                    "scrub() must flag invalid primary superblock");

        // Verify direct fallback mount() from 0x4000000 works without modifying primary on disk
        {
            BtrfsFileSystem fallbackFs(dev);
            TEST_ASSERT(fallbackFs.mount(), "mount() should fall back to backup superblock at 0x4000000");
            std::vector<uint8_t> fbRead;
            size_t fbLen = 0;
            TEST_ASSERT(fallbackFs.readFile("/critical/manifest.txt", 0, 256, fbRead, fbLen) &&
                        std::string(fbRead.begin(), fbRead.end()) == manifestText,
                        "Fallback mount must recover manifest.txt");
        }

        // Repair primary superblock strictly from 0x4000000 on a fresh unmounted instance
        BtrfsFileSystem repairFs(dev);
        BtrfsScrubReport repReport{};
        TEST_ASSERT(repairFs.repair(repReport), "repair() MUST restore primary superblock from 0x4000000");
        TEST_ASSERT(repReport.tornWritesFixed == 1 && repReport.superblockValid && repReport.treeRootsValid,
                    "repair() must report restored primary superblock and valid tree roots");

        // Confirm raw primary superblock at 0x10000 is now valid again
        BtrfsSuperBlock restoredPrimary{};
        TEST_ASSERT(dev->read(BTRFS_SUPER_INFO_OFFSET, &restoredPrimary, sizeof(restoredPrimary)),
                    "Read restored primary SB failed");
        TEST_ASSERT(BtrfsFileSystem::validateSuperblockGeometry(restoredPrimary) &&
                    BtrfsFileSystem::verifySuperblockChecksum(restoredPrimary) &&
                    restoredPrimary.bytenr == BTRFS_SUPER_INFO_OFFSET,
                    "Restored primary superblock at 0x10000 failed validation");

        dev->close();
    }

    // Subsequent brand-new cold mount after repair must recover ALL files, subvolumes, and snapshots
    {
        auto dev = std::make_shared<FileBlockDevice>(imgPath, 0);
        BtrfsFileSystem fs(dev);
        TEST_ASSERT(fs.mount(), "Post-repair cold mount failed");
        TEST_ASSERT(fs.getLabel() == "Backup65MiB", "Recovered label mismatch");

        BtrfsScrubReport postScrub{};
        TEST_ASSERT(fs.scrub(postScrub) && postScrub.checksumErrors == 0 &&
                    postScrub.superblockValid && postScrub.treeRootsValid,
                    "Post-repair volume must scrub 100% clean");

        std::vector<uint8_t> readBuf;
        size_t bytesRead = 0;
        TEST_ASSERT(fs.readFile("/critical/manifest.txt", 0, 256, readBuf, bytesRead), "Read recovered manifest failed");
        TEST_ASSERT(std::string(readBuf.begin(), readBuf.end()) == manifestText, "Recovered manifest mismatch");

        TEST_ASSERT(fs.readFile("/critical/archive.bin", 0, archiveData.size() + 1024, readBuf, bytesRead),
                    "Read recovered 48 KiB archive failed");
        TEST_ASSERT(bytesRead == archiveData.size() && readBuf == archiveData, "Recovered archive bytes mismatch");

        TEST_ASSERT(fs.setCurrentSubvolume(vaultSnapId), "Switch to recovered @vault_snap failed");
        TEST_ASSERT(fs.readFile("/secret.key", 0, 256, readBuf, bytesRead), "Read recovered @vault_snap key failed");
        TEST_ASSERT(std::string(readBuf.begin(), readBuf.end()) == "VAULT-KEY-CRC32C", "Recovered snapshot data mismatch");

        dev->close();
    }

    std::filesystem::remove(imgPath);
    std::cout << "    [PASS] Canonical 0x4000000 backup superblock repair & full cold-remount recovery verified\n";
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
    if (!Test_Cold_Remount_Persistence()) return 1;
    if (!Test_Real_OnDisk_CRC32C_BitRot_Detection()) return 1;
    if (!Test_Backup_Superblock_Recovery_65MiB()) return 1;

    std::cout << "========================================================\n";
    std::cout << "[+] All TitanBtrfs unit tests passed successfully (100% Green)\n";
    std::cout << "========================================================\n";
    return 0;
}
