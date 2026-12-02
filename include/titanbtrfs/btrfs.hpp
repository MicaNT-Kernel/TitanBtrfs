#pragma once

#include "titanbtrfs/device.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <memory>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <chrono>
#include <cstring>
#include <algorithm>
#include <array>
#include <sstream>
#include <iomanip>
#include <mutex>
#include <random>
#include <utility>
#include <compare>

namespace titanbtrfs {

// ============================================================================
// Btrfs On-Disk Magic & Constants
// ============================================================================

constexpr uint64_t BTRFS_SUPER_INFO_OFFSET        = 0x10000;      // 64 KiB primary superblock
constexpr uint64_t BTRFS_SUPER_BACKUP_SMALL_OFF   = 0x20000;      // 128 KiB backup mirror for volumes < 65 MiB
constexpr uint64_t BTRFS_SUPER_BACKUP1_OFFSET     = 0x4000000;    // 64 MiB canonical Linux Btrfs backup mirror 1
constexpr uint64_t BTRFS_SUPER_BACKUP2_OFFSET     = 0x4000000000; // 256 GiB canonical Linux Btrfs backup mirror 2
constexpr uint64_t BTRFS_DATA_REGION_START        = 0x40000;      // 256 KiB start of allocatable B-tree/extent space
constexpr uint64_t BTRFS_MAGIC_OFFSET             = 0x10040;      // 64 KiB + 64 bytes
constexpr const char* BTRFS_MAGIC_STR             = "_BHRfS_M";   // 8 bytes

constexpr uint32_t BTRFS_DEFAULT_SECTOR_SIZE = 4096;
constexpr uint32_t BTRFS_DEFAULT_NODE_SIZE   = 16384;
constexpr uint32_t BTRFS_CSUM_SIZE           = 32;
constexpr size_t   BTRFS_MAX_NAME_LEN        = 255;
constexpr uint8_t  BTRFS_MAX_TREE_LEVEL      = 7;

// Standard Object IDs
constexpr uint64_t BTRFS_ROOT_TREE_OBJECTID     = 1;
constexpr uint64_t BTRFS_EXTENT_TREE_OBJECTID   = 2;
constexpr uint64_t BTRFS_CHUNK_TREE_OBJECTID    = 3;
constexpr uint64_t BTRFS_DEV_TREE_OBJECTID      = 4;
constexpr uint64_t BTRFS_FS_TREE_OBJECTID       = 5; // Default root subvolume
constexpr uint64_t BTRFS_ROOT_TREE_DIR_OBJECTID = 6;
constexpr uint64_t BTRFS_CSUM_TREE_OBJECTID     = 7;
constexpr uint64_t BTRFS_FIRST_FREE_OBJECTID    = 256;
constexpr uint64_t BTRFS_LAST_FREE_OBJECTID     = static_cast<uint64_t>(-256LL);
constexpr uint64_t BTRFS_FIRST_CHUNK_TREE_OBJECTID = 256;
constexpr uint64_t BTRFS_EXTENT_CSUM_OBJECTID   = static_cast<uint64_t>(-10LL);

// Key Types
constexpr uint8_t BTRFS_INODE_ITEM_KEY      = 1;
constexpr uint8_t BTRFS_INODE_REF_KEY       = 12;
constexpr uint8_t BTRFS_INODE_EXTREF_KEY    = 13;
constexpr uint8_t BTRFS_XATTR_ITEM_KEY      = 24;
constexpr uint8_t BTRFS_DIR_ITEM_KEY        = 84;
constexpr uint8_t BTRFS_DIR_INDEX_KEY       = 96;
constexpr uint8_t BTRFS_EXTENT_DATA_KEY     = 108;
constexpr uint8_t BTRFS_EXTENT_CSUM_KEY     = 128;
constexpr uint8_t BTRFS_ROOT_ITEM_KEY       = 132;
constexpr uint8_t BTRFS_ROOT_BACKREF_KEY    = 144;
constexpr uint8_t BTRFS_ROOT_REF_KEY        = 156;
constexpr uint8_t BTRFS_EXTENT_ITEM_KEY     = 168;
constexpr uint8_t BTRFS_FREE_SPACE_INFO_KEY = 198;
constexpr uint8_t BTRFS_DEV_ITEM_KEY        = 216;
constexpr uint8_t BTRFS_CHUNK_ITEM_KEY      = 228;

// File Types (for DirItem)
constexpr uint8_t BTRFS_FT_UNKNOWN  = 0;
constexpr uint8_t BTRFS_FT_REG_FILE = 1;
constexpr uint8_t BTRFS_FT_DIR      = 2;
constexpr uint8_t BTRFS_FT_CHRDEV   = 3;
constexpr uint8_t BTRFS_FT_BLKDEV   = 4;
constexpr uint8_t BTRFS_FT_FIFO     = 5;
constexpr uint8_t BTRFS_FT_SOCK     = 6;
constexpr uint8_t BTRFS_FT_SYMLINK  = 7;

// File Extent Types
constexpr uint8_t BTRFS_FILE_EXTENT_INLINE   = 0;
constexpr uint8_t BTRFS_FILE_EXTENT_REG      = 1;
constexpr uint8_t BTRFS_FILE_EXTENT_PREALLOC = 2;

// Header / Extent / Root / Chunk / Incompat Flags
constexpr uint64_t BTRFS_HEADER_FLAG_WRITTEN            = (1ULL << 0);
constexpr uint64_t BTRFS_EXTENT_FLAG_DATA               = (1ULL << 0);
constexpr uint64_t BTRFS_EXTENT_FLAG_TREE_BLOCK         = (1ULL << 1);
constexpr uint64_t BTRFS_ROOT_FLAG_SNAPSHOT             = (1ULL << 1);
constexpr uint64_t BTRFS_FEATURE_INCOMPAT_METADATA_UUID = (1ULL << 13);

constexpr uint64_t BTRFS_BLOCK_GROUP_DATA    = (1ULL << 0);
constexpr uint64_t BTRFS_BLOCK_GROUP_SYSTEM  = (1ULL << 1);
constexpr uint64_t BTRFS_BLOCK_GROUP_METADATA = (1ULL << 2);
constexpr uint64_t BTRFS_BLOCK_GROUP_RAID0   = (1ULL << 3);
constexpr uint64_t BTRFS_BLOCK_GROUP_RAID1   = (1ULL << 4);
constexpr uint64_t BTRFS_BLOCK_GROUP_DUP     = (1ULL << 5);
constexpr uint64_t BTRFS_BLOCK_GROUP_RAID10  = (1ULL << 6);
constexpr uint64_t BTRFS_BLOCK_GROUP_RAID5   = (1ULL << 7);
constexpr uint64_t BTRFS_BLOCK_GROUP_RAID6   = (1ULL << 8);
constexpr uint64_t BTRFS_BLOCK_GROUP_RAID1C3 = (1ULL << 9);
constexpr uint64_t BTRFS_BLOCK_GROUP_RAID1C4 = (1ULL << 10);

// ============================================================================
// Castagnoli CRC32C Engine
// ============================================================================

class Crc32c {
public:
    static uint32_t Calculate(const void* data, size_t length, uint32_t seed = 0xFFFFFFFFU) {
        static const auto table = GenerateTable();
        const auto* ptr = static_cast<const uint8_t*>(data);
        uint32_t crc = seed;
        for (size_t i = 0; i < length; ++i) {
            crc = table[(crc ^ ptr[i]) & 0xFF] ^ (crc >> 8);
        }
        return crc ^ 0xFFFFFFFFU;
    }

private:
    static std::array<uint32_t, 256> GenerateTable() {
        std::array<uint32_t, 256> tbl{};
        constexpr uint32_t poly = 0x82F63B78U; // Castagnoli polynomial
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t entry = i;
            for (int j = 0; j < 8; ++j) {
                entry = (entry >> 1) ^ ((entry & 1) ? poly : 0);
            }
            tbl[i] = entry;
        }
        return tbl;
    }
};

// ============================================================================
// On-Disk Btrfs Header & Item Structures
// ============================================================================

#pragma pack(push, 1)

struct BtrfsDiskKey {
    uint64_t objectid{0};
    uint8_t  type{0};
    uint64_t offset{0};

    auto operator<=>(const BtrfsDiskKey& other) const noexcept {
        uint64_t lhsObj = objectid;
        uint64_t rhsObj = other.objectid;
        if (lhsObj != rhsObj) return lhsObj <=> rhsObj;
        uint8_t lhsType = type;
        uint8_t rhsType = other.type;
        if (lhsType != rhsType) return lhsType <=> rhsType;
        uint64_t lhsOff = offset;
        uint64_t rhsOff = other.offset;
        return lhsOff <=> rhsOff;
    }
    bool operator==(const BtrfsDiskKey& other) const noexcept {
        uint64_t lhsObj = objectid;
        uint64_t rhsObj = other.objectid;
        uint8_t lhsType = type;
        uint8_t rhsType = other.type;
        uint64_t lhsOff = offset;
        uint64_t rhsOff = other.offset;
        return lhsObj == rhsObj && lhsType == rhsType && lhsOff == rhsOff;
    }
};
static_assert(sizeof(BtrfsDiskKey) == 17, "BtrfsDiskKey must be exactly 17 bytes");

struct BtrfsTimespec {
    int64_t  sec{0};
    uint32_t nsec{0};
};

struct BtrfsInodeItem {
    uint64_t generation{1};
    uint64_t transid{1};
    uint64_t size{0};
    uint64_t nbytes{0};
    uint64_t block_group{0};
    uint32_t nlink{1};
    uint32_t uid{1000};
    uint32_t gid{1000};
    uint32_t mode{0100644}; // S_IFREG | rw-r--r--
    uint64_t rdev{0};
    uint64_t flags{0};
    uint64_t sequence{0};
    uint64_t reserved[4]{0};
    BtrfsTimespec atime;
    BtrfsTimespec ctime;
    BtrfsTimespec mtime;
    BtrfsTimespec otime;
};
static_assert(sizeof(BtrfsInodeItem) == 160, "BtrfsInodeItem must be exactly 160 bytes");

struct BtrfsDevItem {
    uint64_t devid{1};
    uint64_t total_bytes{0};
    uint64_t bytes_used{0};
    uint32_t io_align{4096};
    uint32_t io_width{4096};
    uint32_t sector_size{4096};
    uint64_t type{0};
    uint64_t generation{1};
    uint64_t start_offset{0};
    uint32_t dev_group{0};
    uint8_t  seek_speed{0};
    uint8_t  bandwidth{0};
    uint8_t  uuid[16]{0};
    uint8_t  fsid[16]{0};
};

struct BtrfsSuperBlock {
    uint8_t  csum[BTRFS_CSUM_SIZE]{0};
    uint8_t  fsid[16]{0};
    uint64_t bytenr{BTRFS_SUPER_INFO_OFFSET};
    uint64_t flags{0};
    char     magic[8]{0}; // "_BHRfS_M"
    uint64_t generation{1};
    uint64_t root{0};
    uint64_t chunk_root{0};
    uint64_t log_root{0};
    uint64_t log_root_transid{0};
    uint64_t total_bytes{0};
    uint64_t bytes_used{0};
    uint64_t root_dir_objectid{BTRFS_ROOT_TREE_DIR_OBJECTID};
    uint64_t num_devices{1};
    uint32_t sectorsize{BTRFS_DEFAULT_SECTOR_SIZE};
    uint32_t nodesize{BTRFS_DEFAULT_NODE_SIZE};
    uint32_t leafsize{BTRFS_DEFAULT_NODE_SIZE};
    uint32_t stripesize{4096};
    uint32_t sys_chunk_array_size{0};
    uint64_t chunk_root_generation{1};
    uint64_t compat_flags{0};
    uint64_t compat_ro_flags{0};
    uint64_t incompat_flags{0};
    uint16_t csum_type{0}; // 0 = CRC32C
    uint8_t  root_level{0};
    uint8_t  chunk_root_level{0};
    uint8_t  log_root_level{0};
    BtrfsDevItem dev_item;
    char     label[256]{0};
    uint64_t cache_generation{0};
    uint64_t uuid_tree_generation{0};
    uint8_t  reserved[240]{0};
    uint8_t  sys_chunk_array[2048]{0};
    uint8_t  super_roots_and_pad[4096 - 2859]{0}; // Pad superblock to exact 4096-byte Linux Btrfs layout
};
static_assert(offsetof(BtrfsSuperBlock, magic) == 0x40, "BtrfsSuperBlock::magic must be at offset 0x40");
static_assert(offsetof(BtrfsSuperBlock, sys_chunk_array) == 0x32B, "BtrfsSuperBlock::sys_chunk_array must be at offset 0x32B");
static_assert(sizeof(BtrfsSuperBlock) == 4096, "BtrfsSuperBlock must be exactly 4096 bytes");

struct BtrfsStripe {
    uint64_t devid{0};
    uint64_t offset{0};
    uint8_t  dev_uuid[16]{0};
};
static_assert(sizeof(BtrfsStripe) == 32, "BtrfsStripe must be exactly 32 bytes");

struct BtrfsChunkHeader {
    uint64_t length{0};
    uint64_t owner{0};
    uint64_t stripe_len{0};
    uint64_t type{0};
    uint32_t io_align{0};
    uint32_t io_width{0};
    uint32_t sector_size{0};
    uint16_t num_stripes{0};
    uint16_t sub_stripes{0};
};
static_assert(sizeof(BtrfsChunkHeader) == 48, "BtrfsChunkHeader must be exactly 48 bytes");

struct BtrfsHeader {
    uint8_t  csum[BTRFS_CSUM_SIZE]{0};
    uint8_t  fsid[16]{0};
    uint64_t bytenr{0};
    uint64_t flags{0};
    uint8_t  chunk_tree_uuid[16]{0};
    uint64_t generation{1};
    uint64_t owner{0};
    uint32_t nritems{0};
    uint8_t  level{0}; // 0 = leaf, >0 = interior node
};
static_assert(sizeof(BtrfsHeader) == 101, "BtrfsHeader must be exactly 101 bytes");

struct BtrfsItem {
    BtrfsDiskKey key;
    uint32_t     offset{0};
    uint32_t     size{0};
};
static_assert(sizeof(BtrfsItem) == 25, "BtrfsItem must be exactly 25 bytes");

struct BtrfsKeyPtr {
    BtrfsDiskKey key;
    uint64_t     blockptr{0};
    uint64_t     generation{1};
};
static_assert(sizeof(BtrfsKeyPtr) == 33, "BtrfsKeyPtr must be exactly 33 bytes");

struct BtrfsDirItem {
    BtrfsDiskKey location;
    uint64_t     transid{1};
    uint16_t     data_len{0};
    uint16_t     name_len{0};
    uint8_t      type{BTRFS_FT_REG_FILE};
};

struct BtrfsRootItem {
    BtrfsInodeItem inode;
    uint64_t       generation{1};
    uint64_t       root_dirid{BTRFS_FIRST_FREE_OBJECTID};
    uint64_t       bytenr{0};
    uint64_t       byte_limit{0};
    uint64_t       bytes_used{0};
    uint64_t       last_snapshot{0};
    uint64_t       flags{0};
    uint32_t       refs{1};
    BtrfsDiskKey   drop_progress;
    uint8_t        drop_level{0};
    uint8_t        level{0};
    uint64_t       generation_v2{0};
    uint8_t        subvol_uuid[16]{0};
    uint8_t        parent_uuid[16]{0};
    uint8_t        received_uuid[16]{0};
    uint64_t       ctransid{1};
    uint64_t       otransid{1};
    uint64_t       stransid{0};
    uint64_t       rtransid{0};
    BtrfsTimespec  ctime;
    BtrfsTimespec  otime;
    BtrfsTimespec  stime;
    BtrfsTimespec  rtime;
    uint64_t       reserved[8]{0};
};
static_assert(sizeof(BtrfsRootItem) == 439, "BtrfsRootItem must be exactly 439 bytes");

struct BtrfsRootRef {
    uint64_t dirid{0};
    uint64_t sequence{0};
    uint16_t name_len{0};
};

struct BtrfsFileExtentItem {
    uint64_t generation{1};
    uint64_t ram_bytes{0};
    uint8_t  compression{0};
    uint8_t  encryption{0};
    uint16_t other_encoding{0};
    uint8_t  type{1}; // 0 = inline, 1 = regular, 2 = prealloc
    uint64_t disk_bytenr{0};
    uint64_t disk_num_bytes{0};
    uint64_t offset{0};
    uint64_t num_bytes{0};
};
static_assert(sizeof(BtrfsFileExtentItem) == 53, "BtrfsFileExtentItem must be exactly 53 bytes");
static_assert(offsetof(BtrfsFileExtentItem, disk_bytenr) == 21, "Inline extent header prefix must be 21 bytes");

struct BtrfsExtentItem {
    uint64_t refs{1};
    uint64_t generation{1};
    uint64_t flags{BTRFS_EXTENT_FLAG_DATA};
};
static_assert(sizeof(BtrfsExtentItem) == 24, "BtrfsExtentItem must be exactly 24 bytes");

struct BtrfsAllocCursorItem {
    uint64_t next_alloc_offset{BTRFS_DATA_REGION_START};
    uint64_t next_free_inode{BTRFS_FIRST_FREE_OBJECTID + 1};
    uint64_t next_free_subvol_id{256};
    uint64_t live_metadata_bytes{0};
    uint64_t live_data_bytes{0};
};
static_assert(sizeof(BtrfsAllocCursorItem) == 40, "BtrfsAllocCursorItem must be exactly 40 bytes");

#pragma pack(pop)

constexpr size_t BTRFS_FILE_EXTENT_INLINE_DATA_START = offsetof(BtrfsFileExtentItem, disk_bytenr);
constexpr size_t BTRFS_ROOT_ITEM_V1_SIZE = offsetof(BtrfsRootItem, generation_v2);

// ============================================================================
// High-Level File & Subvolume Representations
// ============================================================================

struct BtrfsSubvolumeInfo {
    uint64_t    id{0};
    uint64_t    parent_id{0};
    std::string name;
    uint64_t    generation{1};
    uint64_t    bytes_used{0};
    bool        is_snapshot{false};
};

struct BtrfsFileInfo {
    uint64_t    inodeNumber{0};
    uint64_t    size{0};
    uint32_t    mode{0};
    uint32_t    nlink{1};
    uint32_t    uid{1000};
    uint32_t    gid{1000};
    uint64_t    mtime{0};
    uint64_t    ctime{0};
    bool        isDirectory{false};
    std::string name;
};

struct BtrfsDirEntry {
    std::string name;
    uint64_t    inodeNumber{0};
    uint8_t     fileType{BTRFS_FT_REG_FILE};
    uint64_t    size{0};
};

struct BtrfsScrubReport {
    uint64_t totalBlocksScanned{0};
    uint64_t totalBytesVerified{0};
    uint64_t checksumErrors{0};
    uint64_t tornWritesFixed{0};
    bool     superblockValid{false};
    bool     treeRootsValid{false};
    std::vector<std::string> errors;
};

// ============================================================================
// Clean-Room Persistent On-Disk Btrfs File System Engine
// ============================================================================

class BtrfsFileSystem {
private:
    struct DiskRange {
        uint64_t start{0};
        uint64_t end{0};
        bool operator<(const DiskRange& other) const noexcept {
            if (start != other.start) return start < other.start;
            return end < other.end;
        }
    };

    struct TreeRootLoc {
        uint64_t bytenr{0};
        uint8_t  level{0};
    };

    struct ChunkStripeEntry {
        uint64_t devid{0};
        uint64_t physOffset{0};
    };

    struct ChunkMapping {
        uint64_t logicalStart{0};
        uint64_t length{0};
        uint64_t type{0};
        uint64_t stripeLen{0};
        std::vector<ChunkStripeEntry> stripes;
    };

    using BTreeItemPair = std::pair<BtrfsDiskKey, std::vector<uint8_t>>;

    struct InodeRecord {
        BtrfsInodeItem item;
        std::string    name;
        uint64_t       parentInode{0};
        std::vector<uint8_t> inlineData;
        // Logical fileOffset -> regular on-disk extent descriptor
        std::map<uint64_t, BtrfsFileExtentItem> extents;
    };

    std::shared_ptr<BlockDevice> device_;
    BtrfsSuperBlock              sb_{};
    mutable std::mutex           fsMutex_;

    // Active subvolumes and hydrated B-tree caches
    uint64_t currentSubvolId_{BTRFS_FS_TREE_OBJECTID};
    std::map<uint64_t, BtrfsSubvolumeInfo> subvolumes_;
    std::map<uint64_t, std::map<uint64_t, InodeRecord>> trees_;
    std::map<uint64_t, std::map<uint64_t, std::vector<BtrfsDirEntry>>> dirEntries_;

    // Persistent B-tree topology & sector-granularity data CRC32C catalog
    std::map<uint64_t, TreeRootLoc>           subvolRoots_;
    std::map<uint64_t, std::vector<uint64_t>> subvolTreeNodes_;
    std::vector<uint64_t>                     chunkTreeNodes_;
    std::vector<uint64_t>                     rootTreeNodes_;
    std::vector<uint64_t>                     extentTreeNodes_;
    std::vector<uint64_t>                     csumTreeNodes_;
    TreeRootLoc                               extentTreeRoot_{};
    TreeRootLoc                               csumTreeRoot_{};

    // Logical sector byte offset -> Castagnoli CRC32C for regular data extents
    std::map<uint64_t, uint32_t>              csumMap_;

    // Logical -> Physical Chunk Tree map (populated from sys_chunk_array & Chunk Tree on Linux Btrfs images;
    // empty means direct 1:1 identity mapping for native TitanBtrfs-formatted volumes)
    std::map<uint64_t, ChunkMapping>          chunkMap_;

    // Copy-on-Write space allocation state (sorted non-overlapping committed live intervals)
    std::vector<DiskRange>                    committedLiveRanges_;
    uint64_t                                  allocCursor_{BTRFS_DATA_REGION_START};

    uint64_t nextFreeInode_{BTRFS_FIRST_FREE_OBJECTID + 1};
    uint64_t nextFreeSubvolId_{256};

public:
    explicit BtrfsFileSystem(std::shared_ptr<BlockDevice> device)
        : device_(std::move(device)) {}

    static bool isPowerOfTwo(uint32_t v) noexcept {
        return v != 0 && (v & (v - 1)) == 0;
    }

    static bool validateSuperblockGeometry(const BtrfsSuperBlock& sb) noexcept {
        if (std::memcmp(sb.magic, BTRFS_MAGIC_STR, 8) != 0) return false;
        if (sb.csum_type != 0) return false; // Only CRC32C (0) is supported
        if (!isPowerOfTwo(sb.sectorsize) || sb.sectorsize < 512 || sb.sectorsize > 65536) return false;
        if (!isPowerOfTwo(sb.nodesize) || sb.nodesize < sb.sectorsize || sb.nodesize < 1024 || sb.nodesize > 65536) return false;
        if (sb.total_bytes == 0) return false;
        if (sb.root_level > BTRFS_MAX_TREE_LEVEL || sb.chunk_root_level > BTRFS_MAX_TREE_LEVEL) return false;
        return true;
    }

    static bool verifySuperblockChecksum(const BtrfsSuperBlock& sb) noexcept {
        const uint8_t* sbData = reinterpret_cast<const uint8_t*>(&sb);
        uint32_t calcCrc = Crc32c::Calculate(sbData + 0x20, sizeof(BtrfsSuperBlock) - 0x20);
        uint32_t diskCrc = 0;
        std::memcpy(&diskCrc, sb.csum, sizeof(uint32_t));
        return calcCrc == diskCrc;
    }

    static bool verifyNodeChecksum(const uint8_t* nodeBuf, uint32_t nodeSize) noexcept {
        if (!nodeBuf || nodeSize < sizeof(BtrfsHeader)) return false;
        uint32_t calcCrc = Crc32c::Calculate(nodeBuf + 0x20, nodeSize - 0x20);
        uint32_t diskCrc = 0;
        std::memcpy(&diskCrc, nodeBuf, sizeof(uint32_t));
        return calcCrc == diskCrc;
    }

    static void stampNodeChecksum(uint8_t* nodeBuf, uint32_t nodeSize) noexcept {
        if (!nodeBuf || nodeSize < sizeof(BtrfsHeader)) return;
        std::memset(nodeBuf, 0, BTRFS_CSUM_SIZE);
        uint32_t crc = Crc32c::Calculate(nodeBuf + 0x20, nodeSize - 0x20);
        std::memcpy(nodeBuf, &crc, sizeof(uint32_t));
    }

    // ------------------------------------------------------------------------
    // Formatting & Mounting
    // ------------------------------------------------------------------------
    bool format(uint64_t totalBytes, uint32_t sectorSize = BTRFS_DEFAULT_SECTOR_SIZE,
                uint32_t nodeSize = BTRFS_DEFAULT_NODE_SIZE, const std::string& label = "Btrfs") {
        std::lock_guard<std::mutex> lock(fsMutex_);

        if (!device_ || totalBytes < 16ULL * 1024ULL * 1024ULL) { // Minimum 16 MiB
            return false;
        }
        if (!isPowerOfTwo(sectorSize) || sectorSize < 512 || sectorSize > 65536) {
            return false;
        }
        if (!isPowerOfTwo(nodeSize) || nodeSize < sectorSize || nodeSize < 1024 || nodeSize > 65536) {
            return false;
        }
        if (device_->size() > 0 && totalBytes > device_->size()) {
            // Ensure backing device can hold totalBytes if raw or smaller than requested
            uint8_t zero = 0;
            if (!device_->write(totalBytes - 1, &zero, 1)) {
                return false;
            }
        }

        // Clear any stale small-volume superblock when formatting a >= 65 MiB canonical volume
        if (hasCanonicalBackup1(totalBytes)) {
            std::vector<uint8_t> zeros(sizeof(BtrfsSuperBlock), 0);
            (void)device_->write(BTRFS_SUPER_BACKUP_SMALL_OFF, zeros.data(), zeros.size());
        }

        sb_ = BtrfsSuperBlock{};
        generateUuid(sb_.fsid);
        generateUuid(sb_.dev_item.uuid);
        std::memcpy(sb_.dev_item.fsid, sb_.fsid, 16);

        std::memcpy(sb_.magic, BTRFS_MAGIC_STR, 8);
        sb_.bytenr = BTRFS_SUPER_INFO_OFFSET;
        sb_.total_bytes = totalBytes;
        sb_.bytes_used = 0;
        sb_.sectorsize = sectorSize;
        sb_.nodesize = nodeSize;
        sb_.leafsize = nodeSize;
        sb_.stripesize = sectorSize;
        sb_.generation = 0; // First commitTransaction() advances generation to 1
        sb_.root = 0;
        sb_.chunk_root = 0;
        sb_.root_dir_objectid = BTRFS_ROOT_TREE_DIR_OBJECTID;
        sb_.num_devices = 1;
        sb_.csum_type = 0; // CRC32C

        sb_.dev_item.devid = 1;
        sb_.dev_item.total_bytes = totalBytes;
        sb_.dev_item.bytes_used = 0;
        sb_.dev_item.io_align = sectorSize;
        sb_.dev_item.io_width = sectorSize;
        sb_.dev_item.sector_size = sectorSize;
        sb_.dev_item.generation = 1;

        size_t cch = std::min(label.size(), size_t(255));
        std::memcpy(sb_.label, label.data(), cch);
        sb_.label[cch] = '\0';

        // Reset in-memory state
        trees_.clear();
        dirEntries_.clear();
        subvolumes_.clear();
        subvolRoots_.clear();
        subvolTreeNodes_.clear();
        chunkTreeNodes_.clear();
        rootTreeNodes_.clear();
        extentTreeNodes_.clear();
        csumTreeNodes_.clear();
        extentTreeRoot_ = {};
        csumTreeRoot_ = {};
        csumMap_.clear();
        chunkMap_.clear();
        committedLiveRanges_.clear();
        allocCursor_ = BTRFS_DATA_REGION_START;
        nextFreeInode_ = BTRFS_FIRST_FREE_OBJECTID + 1;
        nextFreeSubvolId_ = 256;

        // 1. Default Root Subvolume (FS_TREE, ID = 5)
        BtrfsSubvolumeInfo defaultSubvol;
        defaultSubvol.id = BTRFS_FS_TREE_OBJECTID;
        defaultSubvol.parent_id = 0;
        defaultSubvol.name = "@";
        defaultSubvol.generation = 1;
        defaultSubvol.bytes_used = nodeSize;
        defaultSubvol.is_snapshot = false;
        subvolumes_[BTRFS_FS_TREE_OBJECTID] = defaultSubvol;

        // 2. Root Directory Inode (ID = 256) inside FS_TREE
        InodeRecord rootDir{};
        rootDir.name = "/";
        rootDir.parentInode = BTRFS_FIRST_FREE_OBJECTID;
        rootDir.item.generation = 1;
        rootDir.item.transid = 1;
        rootDir.item.mode = 0040755; // S_IFDIR | rwxr-xr-x
        rootDir.item.nlink = 1;
        int64_t sec = currentEpochSeconds();
        rootDir.item.atime.sec = sec;
        rootDir.item.mtime.sec = sec;
        rootDir.item.ctime.sec = sec;
        rootDir.item.otime.sec = sec;

        trees_[BTRFS_FS_TREE_OBJECTID][BTRFS_FIRST_FREE_OBJECTID] = rootDir;
        dirEntries_[BTRFS_FS_TREE_OBJECTID][BTRFS_FIRST_FREE_OBJECTID] = {};
        currentSubvolId_ = BTRFS_FS_TREE_OBJECTID;

        // 3. Persist initial Chunk Tree, FS Tree, CSUM Tree, Extent Tree, Root Tree, and Superblocks
        std::set<uint64_t> dirtySubvols = { BTRFS_FS_TREE_OBJECTID };
        std::vector<DiskRange> emptyTxRanges;
        if (!commitTransactionLocked(dirtySubvols, true, true, emptyTxRanges)) {
            return false;
        }
        return true;
    }

    bool mount() {
        std::lock_guard<std::mutex> lock(fsMutex_);
        if (!device_) return false;

        // 1. Read & CRC32C-verify primary superblock at 0x10000, falling back to backup if damaged or unreachable
        BtrfsSuperBlock loadedSb{};
        bool foundSb = false;

        if (readValidSuperblockAt(BTRFS_SUPER_INFO_OFFSET, loadedSb) && verifyTreeRootReachable(loadedSb)) {
            foundSb = true;
        } else {
            // Canonical backup superblock at 0x4000000 (when device >= 65 MiB), then small backup at 0x20000
            const uint64_t backupOffsets[] = { BTRFS_SUPER_BACKUP1_OFFSET, BTRFS_SUPER_BACKUP_SMALL_OFF };
            for (uint64_t backupOff : backupOffsets) {
                BtrfsSuperBlock candidate{};
                if (readValidSuperblockAt(backupOff, candidate)) {
                    candidate.bytenr = BTRFS_SUPER_INFO_OFFSET;
                    if (verifyTreeRootReachable(candidate)) {
                        loadedSb = candidate;
                        foundSb = true;
                        break;
                    }
                }
            }
        }

        if (!foundSb || loadedSb.root == 0) {
            return false;
        }

        // 2. Bootstrap Chunk Map from superblock sys_chunk_array and read Chunk Tree if present
        std::map<uint64_t, ChunkMapping> loadedChunks;
        if (loadedSb.sys_chunk_array_size > 0) {
            if (!parseSysChunkArray(loadedSb, loadedChunks)) {
                return false;
            }
        }

        std::vector<uint64_t> loadedChunkNodes;
        if (loadedSb.chunk_root != 0) {
            std::vector<BTreeItemPair> chunkItems;
            std::unordered_set<uint64_t> visited;
            if (!readBTree(loadedSb, loadedChunks, loadedSb.chunk_root, BTRFS_CHUNK_TREE_OBJECTID,
                           loadedSb.chunk_root_level, chunkItems, loadedChunkNodes, visited)) {
                return false;
            }
            if (!parseChunkTreeItems(chunkItems, loadedChunks)) {
                return false;
            }
        }

        // 3. Read & CRC32C-verify Root Tree
        std::vector<BTreeItemPair> rootItems;
        std::vector<uint64_t> loadedRootNodes;
        {
            std::unordered_set<uint64_t> visited;
            if (!readBTree(loadedSb, loadedChunks, loadedSb.root, BTRFS_ROOT_TREE_OBJECTID,
                           loadedSb.root_level, rootItems, loadedRootNodes, visited)) {
                return false;
            }
        }

        // Parse Root Tree items
        TreeRootLoc loadedExtentRoot{};
        TreeRootLoc loadedCsumRoot{};
        bool hasExtentRoot = false;
        bool hasCsumRoot = false;

        std::map<uint64_t, BtrfsSubvolumeInfo> loadedSubvols;
        std::map<uint64_t, TreeRootLoc> loadedSubvolRoots;

        for (const auto& [key, payload] : rootItems) {
            const uint64_t keyObj = key.objectid;
            const uint8_t keyType = key.type;
            const uint64_t keyOff = key.offset;

            if (keyType == BTRFS_ROOT_ITEM_KEY) {
                BtrfsRootItem ri{};
                if (!parseRootItemPayload(payload, ri)) return false;
                const uint64_t riBytenr = ri.bytenr;
                const uint8_t riLevel = ri.level;
                if (riBytenr == 0 || riLevel > BTRFS_MAX_TREE_LEVEL) return false;

                if (keyObj == BTRFS_EXTENT_TREE_OBJECTID) {
                    loadedExtentRoot = { riBytenr, riLevel };
                    hasExtentRoot = true;
                } else if (keyObj == BTRFS_CSUM_TREE_OBJECTID) {
                    loadedCsumRoot = { riBytenr, riLevel };
                    hasCsumRoot = true;
                } else if (isSubvolumeObjectId(keyObj)) {
                    BtrfsSubvolumeInfo& info = loadedSubvols[keyObj];
                    info.id = keyObj;
                    info.generation = ri.generation;
                    info.bytes_used = ri.bytes_used;
                    info.is_snapshot = ((ri.flags & BTRFS_ROOT_FLAG_SNAPSHOT) != 0) || (ri.stransid != 0);
                    if (info.name.empty() && keyObj == BTRFS_FS_TREE_OBJECTID) {
                        info.name = "@";
                    }
                    loadedSubvolRoots[keyObj] = { riBytenr, riLevel };
                }
            } else if (keyType == BTRFS_ROOT_BACKREF_KEY) {
                if (!isSubvolumeObjectId(keyObj)) continue;
                if (payload.size() < sizeof(BtrfsRootRef)) return false;
                BtrfsRootRef ref{};
                std::memcpy(&ref, payload.data(), sizeof(ref));
                if (sizeof(BtrfsRootRef) + ref.name_len != payload.size()) return false;

                BtrfsSubvolumeInfo& info = loadedSubvols[keyObj];
                info.id = keyObj;
                info.parent_id = keyOff;
                info.name.assign(reinterpret_cast<const char*>(payload.data() + sizeof(BtrfsRootRef)), ref.name_len);
            }
        }

        // Default FS tree (ID = 5) must exist
        if (loadedSubvols.find(BTRFS_FS_TREE_OBJECTID) == loadedSubvols.end() ||
            loadedSubvolRoots.find(BTRFS_FS_TREE_OBJECTID) == loadedSubvolRoots.end()) {
            return false;
        }
        // Every listed subvolume must have a RootItem
        for (const auto& [subId, info] : loadedSubvols) {
            if (loadedSubvolRoots.find(subId) == loadedSubvolRoots.end()) {
                return false;
            }
        }

        // 4. Read & verify Extent Tree (Allocator Cursor & Free-Space Accounting)
        std::vector<uint64_t> loadedExtentNodes;
        uint64_t loadedAllocCursor = BTRFS_DATA_REGION_START;
        uint64_t loadedNextInode = BTRFS_FIRST_FREE_OBJECTID + 1;
        uint64_t loadedNextSubvol = 256;

        if (hasExtentRoot) {
            std::vector<BTreeItemPair> extentItems;
            std::unordered_set<uint64_t> visited;
            if (!readBTree(loadedSb, loadedChunks, loadedExtentRoot.bytenr, BTRFS_EXTENT_TREE_OBJECTID,
                           loadedExtentRoot.level, extentItems, loadedExtentNodes, visited)) {
                return false;
            }
            for (const auto& [key, payload] : extentItems) {
                if (key.type == BTRFS_FREE_SPACE_INFO_KEY && payload.size() == sizeof(BtrfsAllocCursorItem)) {
                    BtrfsAllocCursorItem cursorItem{};
                    std::memcpy(&cursorItem, payload.data(), sizeof(cursorItem));
                    const uint64_t nextIno = cursorItem.next_free_inode;
                    const uint64_t nextSub = cursorItem.next_free_subvol_id;
                    loadedAllocCursor = cursorItem.next_alloc_offset;
                    loadedNextInode = std::max(loadedNextInode, nextIno);
                    loadedNextSubvol = std::max(loadedNextSubvol, nextSub);
                }
            }
        }

        // 5. Read & verify CSUM Tree (per-sector CRC32C for regular data extents)
        std::vector<uint64_t> loadedCsumNodes;
        std::map<uint64_t, uint32_t> loadedCsums;
        if (hasCsumRoot) {
            std::vector<BTreeItemPair> csumItems;
            std::unordered_set<uint64_t> visited;
            if (!readBTree(loadedSb, loadedChunks, loadedCsumRoot.bytenr, BTRFS_CSUM_TREE_OBJECTID,
                           loadedCsumRoot.level, csumItems, loadedCsumNodes, visited)) {
                return false;
            }
            if (!parseCsumTreeItems(loadedSb, csumItems, loadedCsums)) {
                return false;
            }
        }

        // 6. Read & CRC32C-verify every subvolume/snapshot FS Tree and hydrate inodes, dirs, extents
        std::map<uint64_t, std::map<uint64_t, InodeRecord>> loadedTrees;
        std::map<uint64_t, std::map<uint64_t, std::vector<BtrfsDirEntry>>> loadedDirEntries;
        std::map<uint64_t, std::vector<uint64_t>> loadedSubvolNodes;
        std::vector<DiskRange> liveRanges;

        auto addNodeRanges = [&](const std::vector<uint64_t>& nodes) {
            const uint32_t ns = loadedSb.nodesize;
            for (uint64_t addr : nodes) {
                liveRanges.push_back({ addr, addr + ns });
            }
        };
        addNodeRanges(loadedChunkNodes);
        addNodeRanges(loadedRootNodes);
        addNodeRanges(loadedExtentNodes);
        addNodeRanges(loadedCsumNodes);

        for (const auto& [subId, rootLoc] : loadedSubvolRoots) {
            std::vector<BTreeItemPair> fsItems;
            std::vector<uint64_t> subNodes;
            std::unordered_set<uint64_t> visited;
            if (!readBTree(loadedSb, loadedChunks, rootLoc.bytenr, subId, rootLoc.level, fsItems, subNodes, visited)) {
                return false;
            }
            loadedSubvolNodes[subId] = subNodes;
            addNodeRanges(subNodes);

            auto& tree = loadedTrees[subId];
            auto& dirs = loadedDirEntries[subId];

            // Pass 1: Inode items
            for (const auto& [key, payload] : fsItems) {
                if (key.type == BTRFS_INODE_ITEM_KEY) {
                    if (payload.size() != sizeof(BtrfsInodeItem)) return false;
                    const uint64_t objId = key.objectid;
                    InodeRecord rec{};
                    std::memcpy(&rec.item, payload.data(), sizeof(rec.item));
                    if (objId == BTRFS_FIRST_FREE_OBJECTID) {
                        rec.name = "/";
                        rec.parentInode = BTRFS_FIRST_FREE_OBJECTID;
                        dirs[BTRFS_FIRST_FREE_OBJECTID];
                    } else if ((rec.item.mode & 0040000) != 0) {
                        dirs[objId];
                    }
                    tree[objId] = std::move(rec);
                    if (objId < BTRFS_LAST_FREE_OBJECTID && objId >= loadedNextInode) {
                        loadedNextInode = objId + 1;
                    }
                }
            }

            if (tree.find(BTRFS_FIRST_FREE_OBJECTID) == tree.end()) {
                return false;
            }

            // Pass 2: Directory index items (canonical ordering & parent links)
            for (const auto& [key, payload] : fsItems) {
                if (key.type == BTRFS_DIR_INDEX_KEY) {
                    if (payload.size() < sizeof(BtrfsDirItem)) return false;
                    const uint64_t parentObj = key.objectid;
                    BtrfsDirItem di{};
                    std::memcpy(&di, payload.data(), sizeof(di));
                    if (sizeof(BtrfsDirItem) + di.name_len + di.data_len != payload.size()) return false;
                    if (di.name_len == 0 || di.name_len > BTRFS_MAX_NAME_LEN) return false;

                    std::string entryName(reinterpret_cast<const char*>(payload.data() + sizeof(BtrfsDirItem)), di.name_len);
                    if (!isValidComponentName(entryName)) return false;
                    const uint64_t childIno = di.location.objectid;
                    if (childIno == parentObj && parentObj != BTRFS_FIRST_FREE_OBJECTID) return false;

                    BtrfsDirEntry entry;
                    entry.name = entryName;
                    entry.inodeNumber = childIno;
                    entry.fileType = di.type;
                    entry.size = 0;

                    auto childIt = tree.find(childIno);
                    if (childIt != tree.end()) {
                        childIt->second.name = entryName;
                        childIt->second.parentInode = parentObj;
                        entry.size = childIt->second.item.size;
                    }
                    dirs[parentObj].push_back(std::move(entry));
                }
            }

            // Pass 3: Extent data items (inline data, regular extents, sparse holes, prealloc)
            for (const auto& [key, payload] : fsItems) {
                if (key.type == BTRFS_EXTENT_DATA_KEY) {
                    const uint64_t objId = key.objectid;
                    const uint64_t fileOff = key.offset;
                    auto inoIt = tree.find(objId);
                    if (inoIt == tree.end()) return false;
                    if (payload.size() < BTRFS_FILE_EXTENT_INLINE_DATA_START) return false;

                    uint8_t extType = payload[offsetof(BtrfsFileExtentItem, type)];
                    if (extType == BTRFS_FILE_EXTENT_INLINE) {
                        if (fileOff != 0) return false;
                        inoIt->second.inlineData.assign(
                            payload.begin() + static_cast<std::ptrdiff_t>(BTRFS_FILE_EXTENT_INLINE_DATA_START),
                            payload.end());
                        const uint64_t inoSize = inoIt->second.item.size;
                        if (inoIt->second.inlineData.size() < inoSize && inoSize <= loadedSb.nodesize) {
                            inoIt->second.inlineData.resize(static_cast<size_t>(inoSize), 0);
                        }
                    } else if (extType == BTRFS_FILE_EXTENT_REG || extType == BTRFS_FILE_EXTENT_PREALLOC) {
                        if (payload.size() != sizeof(BtrfsFileExtentItem)) return false;
                        BtrfsFileExtentItem ext{};
                        std::memcpy(&ext, payload.data(), sizeof(ext));
                        if (!validateRegularExtentBounds(loadedSb, loadedChunks, ext)) return false;

                        inoIt->second.extents[fileOff] = ext;
                        const uint64_t dByte = ext.disk_bytenr;
                        const uint64_t dLen = ext.disk_num_bytes;
                        if (extType == BTRFS_FILE_EXTENT_REG && dByte != 0 && dLen > 0) {
                            liveRanges.push_back({ dByte, dByte + dLen });
                        }
                    } else {
                        return false;
                    }
                }
            }

            if (subId >= loadedNextSubvol) {
                loadedNextSubvol = subId + 1;
            }
        }

        // Normalize allocator cursor within valid bounds
        if (loadedAllocCursor < BTRFS_DATA_REGION_START || loadedAllocCursor >= loadedSb.total_bytes) {
            loadedAllocCursor = BTRFS_DATA_REGION_START;
        }
        loadedAllocCursor = alignUp(loadedAllocCursor, loadedSb.sectorsize);

        // 7. Atomically swap all hydrated state into member fields
        sb_ = loadedSb;
        subvolumes_ = std::move(loadedSubvols);
        trees_ = std::move(loadedTrees);
        dirEntries_ = std::move(loadedDirEntries);
        subvolRoots_ = std::move(loadedSubvolRoots);
        subvolTreeNodes_ = std::move(loadedSubvolNodes);
        chunkTreeNodes_ = std::move(loadedChunkNodes);
        rootTreeNodes_ = std::move(loadedRootNodes);
        extentTreeNodes_ = std::move(loadedExtentNodes);
        csumTreeNodes_ = std::move(loadedCsumNodes);
        extentTreeRoot_ = loadedExtentRoot;
        csumTreeRoot_ = loadedCsumRoot;
        csumMap_ = std::move(loadedCsums);
        chunkMap_ = std::move(loadedChunks);
        committedLiveRanges_ = mergeRanges(std::move(liveRanges));
        allocCursor_ = loadedAllocCursor;
        nextFreeInode_ = loadedNextInode;
        nextFreeSubvolId_ = loadedNextSubvol;
        currentSubvolId_ = BTRFS_FS_TREE_OBJECTID;

        return true;
    }

    // ------------------------------------------------------------------------
    // Volume & Superblock Telemetry
    // ------------------------------------------------------------------------
    uint64_t getTotalBytes() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        return sb_.total_bytes;
    }
    uint64_t getBytesUsed() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        return sb_.bytes_used;
    }
    uint32_t getSectorSize() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        return sb_.sectorsize ? sb_.sectorsize : BTRFS_DEFAULT_SECTOR_SIZE;
    }
    uint32_t getNodeSize() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        return sb_.nodesize ? sb_.nodesize : BTRFS_DEFAULT_NODE_SIZE;
    }
    uint64_t getGeneration() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        return sb_.generation;
    }
    std::string getLabel() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        size_t len = ::strnlen(sb_.label, sizeof(sb_.label));
        return std::string(sb_.label, len);
    }
    uint64_t getCommittedLiveRangeBytes() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        uint64_t total = 0;
        for (const auto& r : committedLiveRanges_) {
            if (r.end > r.start) total += (r.end - r.start);
        }
        return total;
    }
    size_t getLiveDataExtentCount() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        return collectLiveDataExtents().size();
    }
    size_t getCsumEntryCount() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        return csumMap_.size();
    }
    uint8_t getSubvolumeTreeLevel(uint64_t subvolId = BTRFS_FS_TREE_OBJECTID) const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        auto it = subvolRoots_.find(subvolId);
        return (it != subvolRoots_.end()) ? it->second.level : 0;
    }

    // ------------------------------------------------------------------------
    // Subvolume Management
    // ------------------------------------------------------------------------
    bool listSubvolumes(std::vector<BtrfsSubvolumeInfo>& outSubvols) const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        outSubvols.clear();
        for (const auto& [id, info] : subvolumes_) {
            outSubvols.push_back(info);
        }
        return !outSubvols.empty();
    }

    bool setCurrentSubvolume(uint64_t subvolId) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        if (subvolumes_.find(subvolId) == subvolumes_.end()) {
            return false;
        }
        currentSubvolId_ = subvolId;
        return true;
    }

    uint64_t getCurrentSubvolumeId() const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        return currentSubvolId_;
    }

    bool createSubvolume(const std::string& name, uint64_t parentId = BTRFS_FS_TREE_OBJECTID, uint64_t* outId = nullptr) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        if (!isValidComponentName(name)) return false;
        if (subvolumes_.find(parentId) == subvolumes_.end()) return false;
        if (findChildInode(BTRFS_FIRST_FREE_OBJECTID, name, parentId) != 0) return false;

        uint64_t savedNextSubvol = nextFreeSubvolId_;
        uint64_t savedNextInode = nextFreeInode_;

        uint64_t newSubvolId = nextFreeSubvolId_++;
        uint64_t nextGen = sb_.generation + 1;
        int64_t sec = currentEpochSeconds();

        BtrfsSubvolumeInfo sub;
        sub.id = newSubvolId;
        sub.parent_id = parentId;
        sub.name = name;
        sub.generation = nextGen;
        sub.bytes_used = sb_.nodesize;
        sub.is_snapshot = false;

        subvolumes_[newSubvolId] = sub;

        // Initialize Root directory for new subvolume
        InodeRecord rootDir{};
        rootDir.name = "/";
        rootDir.parentInode = BTRFS_FIRST_FREE_OBJECTID;
        rootDir.item.generation = nextGen;
        rootDir.item.transid = nextGen;
        rootDir.item.mode = 0040755;
        rootDir.item.nlink = 1;
        rootDir.item.atime.sec = sec;
        rootDir.item.mtime.sec = sec;
        rootDir.item.ctime.sec = sec;
        rootDir.item.otime.sec = sec;
        trees_[newSubvolId][BTRFS_FIRST_FREE_OBJECTID] = rootDir;
        dirEntries_[newSubvolId][BTRFS_FIRST_FREE_OBJECTID] = {};

        // Allocate a distinct subvolume reference inode inside parent (NEVER parent root inode 256!)
        uint64_t refInode = nextFreeInode_++;
        InodeRecord subvolRef{};
        subvolRef.name = name;
        subvolRef.parentInode = BTRFS_FIRST_FREE_OBJECTID;
        subvolRef.item.generation = nextGen;
        subvolRef.item.transid = nextGen;
        subvolRef.item.mode = 0040755;
        subvolRef.item.nlink = 1;
        subvolRef.item.atime.sec = sec;
        subvolRef.item.mtime.sec = sec;
        subvolRef.item.ctime.sec = sec;
        subvolRef.item.otime.sec = sec;
        trees_[parentId][refInode] = subvolRef;
        dirEntries_[parentId][refInode] = {};

        BtrfsDirEntry entry;
        entry.name = name;
        entry.inodeNumber = refInode;
        entry.fileType = BTRFS_FT_DIR;
        dirEntries_[parentId][BTRFS_FIRST_FREE_OBJECTID].push_back(entry);

        std::set<uint64_t> dirtySubvols = { newSubvolId, parentId };
        std::vector<DiskRange> emptyTxRanges;
        if (!commitTransactionLocked(dirtySubvols, false, false, emptyTxRanges)) {
            subvolumes_.erase(newSubvolId);
            trees_.erase(newSubvolId);
            dirEntries_.erase(newSubvolId);
            trees_[parentId].erase(refInode);
            dirEntries_[parentId].erase(refInode);
            auto& pEntries = dirEntries_[parentId][BTRFS_FIRST_FREE_OBJECTID];
            pEntries.erase(std::remove_if(pEntries.begin(), pEntries.end(),
                [refInode](const BtrfsDirEntry& e) { return e.inodeNumber == refInode; }), pEntries.end());
            nextFreeSubvolId_ = savedNextSubvol;
            nextFreeInode_ = savedNextInode;
            return false;
        }

        if (outId) *outId = newSubvolId;
        return true;
    }

    bool createSnapshot(uint64_t sourceSubvolId, const std::string& snapshotName, uint64_t* outId = nullptr) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        auto it = subvolumes_.find(sourceSubvolId);
        if (it == subvolumes_.end() || !isValidComponentName(snapshotName)) return false;

        uint64_t savedNextSubvol = nextFreeSubvolId_;
        uint64_t snapId = nextFreeSubvolId_++;
        uint64_t nextGen = sb_.generation + 1;

        BtrfsSubvolumeInfo snap;
        snap.id = snapId;
        snap.parent_id = sourceSubvolId;
        snap.name = snapshotName;
        snap.generation = nextGen;
        snap.bytes_used = it->second.bytes_used;
        snap.is_snapshot = true;

        subvolumes_[snapId] = snap;

        // Instant Copy-on-Write: clone metadata references (regular disk extents are shared zero-copy!)
        trees_[snapId] = trees_[sourceSubvolId];
        dirEntries_[snapId] = dirEntries_[sourceSubvolId];

        std::set<uint64_t> dirtySubvols = { snapId };
        std::vector<DiskRange> emptyTxRanges;
        if (!commitTransactionLocked(dirtySubvols, false, false, emptyTxRanges)) {
            subvolumes_.erase(snapId);
            trees_.erase(snapId);
            dirEntries_.erase(snapId);
            nextFreeSubvolId_ = savedNextSubvol;
            return false;
        }

        if (outId) *outId = snapId;
        return true;
    }

    // ------------------------------------------------------------------------
    // File & Directory Operations
    // ------------------------------------------------------------------------
    bool createFile(const std::string& path, uint32_t mode = 0100644) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        if (trees_.find(currentSubvolId_) == trees_.end()) return false;

        std::string parentPath, fileName;
        splitPath(path, parentPath, fileName);
        if (!isValidComponentName(fileName)) return false;

        uint64_t parentInode = resolvePath(parentPath, currentSubvolId_);
        if (parentInode == 0) return false;

        auto parentIt = trees_[currentSubvolId_].find(parentInode);
        if (parentIt == trees_[currentSubvolId_].end() || !(parentIt->second.item.mode & 0040000)) {
            return false;
        }

        if (findChildInode(parentInode, fileName, currentSubvolId_) != 0) {
            return false;
        }

        uint64_t savedNextInode = nextFreeInode_;
        uint64_t newInode = nextFreeInode_++;
        uint64_t nextGen = sb_.generation + 1;
        int64_t sec = currentEpochSeconds();

        InodeRecord rec{};
        rec.name = fileName;
        rec.parentInode = parentInode;
        rec.item.generation = nextGen;
        rec.item.transid = nextGen;
        rec.item.mode = (mode & ~0170000U) | 0100000U; // S_IFREG
        rec.item.size = 0;
        rec.item.nbytes = 0;
        rec.item.nlink = 1;
        rec.item.atime.sec = sec;
        rec.item.mtime.sec = sec;
        rec.item.ctime.sec = sec;
        rec.item.otime.sec = sec;

        trees_[currentSubvolId_][newInode] = rec;

        BtrfsDirEntry entry;
        entry.name = fileName;
        entry.inodeNumber = newInode;
        entry.fileType = BTRFS_FT_REG_FILE;
        entry.size = 0;
        dirEntries_[currentSubvolId_][parentInode].push_back(entry);

        std::set<uint64_t> dirtySubvols = { currentSubvolId_ };
        std::vector<DiskRange> emptyTxRanges;
        if (!commitTransactionLocked(dirtySubvols, false, false, emptyTxRanges)) {
            trees_[currentSubvolId_].erase(newInode);
            auto& entries = dirEntries_[currentSubvolId_][parentInode];
            entries.erase(std::remove_if(entries.begin(), entries.end(),
                [newInode](const BtrfsDirEntry& e) { return e.inodeNumber == newInode; }), entries.end());
            nextFreeInode_ = savedNextInode;
            return false;
        }
        return true;
    }

    bool createDirectory(const std::string& path, uint32_t mode = 0040755) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        if (trees_.find(currentSubvolId_) == trees_.end()) return false;

        std::string parentPath, dirName;
        splitPath(path, parentPath, dirName);
        if (!isValidComponentName(dirName)) return false;

        uint64_t parentInode = resolvePath(parentPath, currentSubvolId_);
        if (parentInode == 0) return false;

        auto parentIt = trees_[currentSubvolId_].find(parentInode);
        if (parentIt == trees_[currentSubvolId_].end() || !(parentIt->second.item.mode & 0040000)) {
            return false;
        }

        if (findChildInode(parentInode, dirName, currentSubvolId_) != 0) {
            return false;
        }

        uint64_t savedNextInode = nextFreeInode_;
        uint64_t newInode = nextFreeInode_++;
        uint64_t nextGen = sb_.generation + 1;
        int64_t sec = currentEpochSeconds();

        InodeRecord rec{};
        rec.name = dirName;
        rec.parentInode = parentInode;
        rec.item.generation = nextGen;
        rec.item.transid = nextGen;
        rec.item.mode = (mode & ~0170000U) | 0040000U; // S_IFDIR
        rec.item.size = 0;
        rec.item.nbytes = 0;
        rec.item.nlink = 1;
        rec.item.atime.sec = sec;
        rec.item.mtime.sec = sec;
        rec.item.ctime.sec = sec;
        rec.item.otime.sec = sec;

        trees_[currentSubvolId_][newInode] = rec;
        dirEntries_[currentSubvolId_][newInode] = {};

        BtrfsDirEntry entry;
        entry.name = dirName;
        entry.inodeNumber = newInode;
        entry.fileType = BTRFS_FT_DIR;
        entry.size = 0;
        dirEntries_[currentSubvolId_][parentInode].push_back(entry);

        std::set<uint64_t> dirtySubvols = { currentSubvolId_ };
        std::vector<DiskRange> emptyTxRanges;
        if (!commitTransactionLocked(dirtySubvols, false, false, emptyTxRanges)) {
            trees_[currentSubvolId_].erase(newInode);
            dirEntries_[currentSubvolId_].erase(newInode);
            auto& entries = dirEntries_[currentSubvolId_][parentInode];
            entries.erase(std::remove_if(entries.begin(), entries.end(),
                [newInode](const BtrfsDirEntry& e) { return e.inodeNumber == newInode; }), entries.end());
            nextFreeInode_ = savedNextInode;
            return false;
        }
        return true;
    }

    bool writeFile(const std::string& path, uint64_t offset, const std::vector<uint8_t>& data, size_t& bytesWritten) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        bytesWritten = 0;
        if (!device_) return false;
        if (offset > UINT64_MAX - data.size()) return false;
        const uint64_t endPos = offset + data.size();
        if (sb_.total_bytes > 0 && endPos > sb_.total_bytes) return false;
        if (endPos > (256ULL * 1024ULL * 1024ULL)) return false;

        auto subIt = trees_.find(currentSubvolId_);
        if (subIt == trees_.end()) return false;

        uint64_t ino = resolvePath(path, currentSubvolId_);
        if (ino == 0) return false;

        auto& tree = subIt->second;
        auto it = tree.find(ino);
        if (it == tree.end() || (it->second.item.mode & 0040000)) return false;

        InodeRecord backupRec = it->second;
        auto backupCsums = csumMap_;
        uint64_t savedAllocCursor = allocCursor_;

        auto& rec = it->second;
        const uint64_t oldSize = rec.item.size;
        const uint64_t newSize = std::max(oldSize, endPos);
        const uint32_t maxInline = computeMaxInlineSize(sb_.sectorsize, sb_.nodesize);
        const uint64_t chunkSize = computeExtentChunkSize(sb_.sectorsize);
        const uint64_t nextGen = sb_.generation + 1;

        std::vector<DiskRange> txAllocRanges;
        bool csumDirty = false;

        if (newSize <= maxInline) {
            // Keep / store as inline extent inside the FS Tree leaf
            if (!rec.extents.empty()) {
                // Hydrate existing regular extent bytes before demoting back to inline
                std::vector<uint8_t> existingBuf(static_cast<size_t>(newSize), 0);
                auto extIt = rec.extents.find(0);
                if (extIt != rec.extents.end() && oldSize > 0) {
                    const uint64_t extDiskLen = extIt->second.disk_num_bytes;
                    const size_t toRead = static_cast<size_t>(std::min<uint64_t>({ oldSize, newSize, extDiskLen }));
                    if (toRead > 0 && !readVerifiedExtentSlice(extIt->second, 0, toRead, existingBuf.data())) {
                        rec = std::move(backupRec);
                        csumMap_ = std::move(backupCsums);
                        allocCursor_ = savedAllocCursor;
                        return false;
                    }
                }
                rec.inlineData = std::move(existingBuf);
                rec.extents.clear();
                csumDirty = true;
            } else if (rec.inlineData.size() < newSize) {
                rec.inlineData.resize(static_cast<size_t>(newSize), 0);
            }
            if (!data.empty()) {
                std::memcpy(rec.inlineData.data() + offset, data.data(), data.size());
            }
            rec.item.size = newSize;
            rec.item.nbytes = newSize;
        } else {
            // Disk-backed regular CoW extent(s) with per-sector CRC32C
            // Step A: If file previously stored inline data, promote it to Chunk 0 on disk first
            std::vector<uint8_t> promotedInline;
            bool hadInline = !rec.inlineData.empty();
            if (hadInline) {
                promotedInline = std::move(rec.inlineData);
                rec.inlineData.clear();
            }

            // Determine range of chunks that need CoW update
            std::set<uint64_t> chunksToWrite;
            if (hadInline) {
                chunksToWrite.insert(0);
            }
            if (!data.empty()) {
                uint64_t firstChunk = (offset / chunkSize) * chunkSize;
                uint64_t lastChunk = ((endPos - 1) / chunkSize) * chunkSize;
                for (uint64_t cOff = firstChunk; cOff <= lastChunk; cOff += chunkSize) {
                    chunksToWrite.insert(cOff);
                }
            }

            for (uint64_t chunkOff : chunksToWrite) {
                uint64_t chunkEndLimit = std::min(newSize, chunkOff + chunkSize);
                uint64_t chunkLogicalLen = (chunkEndLimit > chunkOff) ? (chunkEndLimit - chunkOff) : 0;
                if (chunkLogicalLen == 0) continue;

                // Load existing bytes for this chunk (either from promotedInline or existing disk extent)
                std::vector<uint8_t> chunkBuf(static_cast<size_t>(chunkLogicalLen), 0);
                if (hadInline && chunkOff == 0) {
                    size_t copyLen = std::min(promotedInline.size(), chunkBuf.size());
                    if (copyLen > 0) {
                        std::memcpy(chunkBuf.data(), promotedInline.data(), copyLen);
                    }
                } else {
                    auto extIt = rec.extents.find(chunkOff);
                    if (extIt != rec.extents.end()) {
                        const uint64_t extDiskLen = extIt->second.disk_num_bytes;
                        uint64_t existingReadable = std::min<uint64_t>(extDiskLen, chunkLogicalLen);
                        if (existingReadable > 0 &&
                            !readVerifiedExtentSlice(extIt->second, 0, static_cast<size_t>(existingReadable), chunkBuf.data())) {
                            rec = std::move(backupRec);
                            csumMap_ = std::move(backupCsums);
                            allocCursor_ = savedAllocCursor;
                            return false;
                        }
                    }
                }

                // Overlay newly written bytes falling within [chunkOff .. chunkOff + chunkLogicalLen)
                if (!data.empty()) {
                    uint64_t ovStart = std::max(offset, chunkOff);
                    uint64_t ovEnd = std::min(endPos, chunkOff + chunkLogicalLen);
                    if (ovEnd > ovStart) {
                        std::memcpy(chunkBuf.data() + (ovStart - chunkOff),
                                    data.data() + (ovStart - offset),
                                    static_cast<size_t>(ovEnd - ovStart));
                    }
                }

                // CoW-allocate and write sector-aligned data extent + stage sector CRC32Cs
                BtrfsFileExtentItem newExt{};
                if (!writeCowDataExtent(chunkBuf, nextGen, txAllocRanges, newExt)) {
                    rec = std::move(backupRec);
                    csumMap_ = std::move(backupCsums);
                    allocCursor_ = savedAllocCursor;
                    return false;
                }
                rec.extents[chunkOff] = newExt;
                csumDirty = true;
            }

            rec.item.size = newSize;
            rec.item.nbytes = computeInodeNBytes(rec);
        }

        int64_t sec = currentEpochSeconds();
        rec.item.transid = nextGen;
        rec.item.mtime.sec = sec;
        rec.item.ctime.sec = sec;

        // Update directory entry size cache
        uint64_t oldDirEntrySize = oldSize;
        for (auto& entry : dirEntries_[currentSubvolId_][rec.parentInode]) {
            if (entry.inodeNumber == ino) {
                oldDirEntrySize = entry.size;
                entry.size = rec.item.size;
                break;
            }
        }

        std::set<uint64_t> dirtySubvols = { currentSubvolId_ };
        if (!commitTransactionLocked(dirtySubvols, false, csumDirty, txAllocRanges)) {
            rec = std::move(backupRec);
            csumMap_ = std::move(backupCsums);
            allocCursor_ = savedAllocCursor;
            for (auto& entry : dirEntries_[currentSubvolId_][rec.parentInode]) {
                if (entry.inodeNumber == ino) {
                    entry.size = oldDirEntrySize;
                    break;
                }
            }
            return false;
        }

        bytesWritten = data.size();
        return true;
    }

    bool readFile(const std::string& path, uint64_t offset, size_t size, std::vector<uint8_t>& data, size_t& bytesRead) const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        bytesRead = 0;
        data.clear();

        auto subIt = trees_.find(currentSubvolId_);
        if (subIt == trees_.end()) return false;

        uint64_t ino = resolvePath(path, currentSubvolId_);
        if (ino == 0) return false;

        const auto& tree = subIt->second;
        auto it = tree.find(ino);
        if (it == tree.end() || (it->second.item.mode & 0040000)) return false;

        const auto& rec = it->second;
        if (offset >= rec.item.size || size == 0) {
            return true; // EOF, 0 bytes read
        }

        const uint64_t available = rec.item.size - offset;
        const size_t toRead = static_cast<size_t>(std::min<uint64_t>(size, available));
        data.assign(toRead, 0);

        if (rec.extents.empty()) {
            // Inline extent (already verified via FS Tree leaf CRC32C)
            if (offset < rec.inlineData.size()) {
                size_t copyLen = std::min<size_t>(toRead, static_cast<size_t>(rec.inlineData.size() - offset));
                if (copyLen > 0) {
                    std::memcpy(data.data(), rec.inlineData.data() + offset, copyLen);
                }
            }
            bytesRead = toRead;
            return true;
        }

        // Regular disk-backed extents (supporting arbitrary Linux Btrfs extent spans, offsets, prealloc, and sparse holes)
        const uint64_t readEnd = offset + toRead;
        uint64_t cur = offset;

        while (cur < readEnd) {
            auto nextIt = rec.extents.upper_bound(cur);
            if (nextIt != rec.extents.begin()) {
                auto prevIt = std::prev(nextIt);
                const uint64_t extStart = prevIt->first;
                const BtrfsFileExtentItem& ext = prevIt->second;
                const uint8_t extType = ext.type;
                const uint64_t extDiskBytenr = ext.disk_bytenr;
                const uint64_t extDiskNumBytes = ext.disk_num_bytes;
                const uint64_t extOffset = ext.offset;
                const uint64_t extNumBytes = ext.num_bytes ? uint64_t(ext.num_bytes) : extDiskNumBytes;
                const uint64_t extEnd = (extNumBytes <= UINT64_MAX - extStart) ? (extStart + extNumBytes) : UINT64_MAX;

                if (cur < extEnd) {
                    const uint64_t step = std::min<uint64_t>(readEnd - cur, extEnd - cur);
                    if (extType == BTRFS_FILE_EXTENT_REG && extDiskBytenr != 0 && extDiskNumBytes > 0) {
                        const uint64_t delta = cur - extStart;
                        if (delta <= UINT64_MAX - extOffset) {
                            const uint64_t inExtOff = extOffset + delta;
                            if (inExtOff < extDiskNumBytes) {
                                const uint64_t diskReadable = std::min<uint64_t>(step, extDiskNumBytes - inExtOff);
                                if (!readVerifiedExtentSlice(ext, inExtOff, static_cast<size_t>(diskReadable),
                                                             data.data() + (cur - offset))) {
                                    data.clear();
                                    bytesRead = 0;
                                    return false;
                                }
                            }
                        }
                    }
                    // Sparse hole (disk_bytenr == 0) or PREALLOC stays zero-filled
                    cur += step;
                    continue;
                }
            }
            // Gap before next extent (e.g. Linux Btrfs no-holes sparse region) remains 0
            cur = (nextIt != rec.extents.end()) ? std::min<uint64_t>(readEnd, nextIt->first) : readEnd;
        }

        bytesRead = toRead;
        return true;
    }

    bool getFileInfo(const std::string& path, BtrfsFileInfo& outInfo) const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        auto subIt = trees_.find(currentSubvolId_);
        if (subIt == trees_.end()) return false;

        uint64_t ino = resolvePath(path, currentSubvolId_);
        if (ino == 0) return false;

        const auto& tree = subIt->second;
        auto it = tree.find(ino);
        if (it == tree.end()) return false;

        const auto& rec = it->second;
        outInfo.inodeNumber = ino;
        outInfo.name = rec.name;
        outInfo.size = rec.item.size;
        outInfo.mode = rec.item.mode;
        outInfo.nlink = rec.item.nlink;
        outInfo.uid = rec.item.uid;
        outInfo.gid = rec.item.gid;
        outInfo.mtime = static_cast<uint64_t>(rec.item.mtime.sec);
        outInfo.ctime = static_cast<uint64_t>(rec.item.ctime.sec);
        outInfo.isDirectory = (rec.item.mode & 0040000) != 0;
        return true;
    }

    bool listDirectory(const std::string& path, std::vector<BtrfsDirEntry>& outEntries) const {
        std::lock_guard<std::mutex> lock(fsMutex_);
        outEntries.clear();
        uint64_t ino = resolvePath(path, currentSubvolId_);
        if (ino == 0) return false;

        auto subIt = dirEntries_.find(currentSubvolId_);
        if (subIt == dirEntries_.end()) return false;

        auto dirIt = subIt->second.find(ino);
        if (dirIt == subIt->second.end()) return true;

        outEntries = dirIt->second;
        return true;
    }

    bool deleteFile(const std::string& path) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        auto subIt = trees_.find(currentSubvolId_);
        if (subIt == trees_.end()) return false;

        std::string parentPath, fileName;
        splitPath(path, parentPath, fileName);

        uint64_t parentInode = resolvePath(parentPath, currentSubvolId_);
        if (parentInode == 0) return false;

        uint64_t ino = findChildInode(parentInode, fileName, currentSubvolId_);
        if (ino == 0) return false;

        auto& tree = subIt->second;
        auto it = tree.find(ino);
        if (it == tree.end() || (it->second.item.mode & 0040000)) return false;

        InodeRecord savedRec = it->second;
        bool hadExtents = !savedRec.extents.empty();
        auto savedEntries = dirEntries_[currentSubvolId_][parentInode];

        tree.erase(it);
        auto& entries = dirEntries_[currentSubvolId_][parentInode];
        entries.erase(std::remove_if(entries.begin(), entries.end(),
            [ino](const BtrfsDirEntry& e) { return e.inodeNumber == ino; }), entries.end());

        std::set<uint64_t> dirtySubvols = { currentSubvolId_ };
        std::vector<DiskRange> emptyTxRanges;
        if (!commitTransactionLocked(dirtySubvols, false, hadExtents, emptyTxRanges)) {
            tree[ino] = std::move(savedRec);
            dirEntries_[currentSubvolId_][parentInode] = std::move(savedEntries);
            return false;
        }
        return true;
    }

    bool removeDirectory(const std::string& path) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        if (path == "/" || path.empty()) return false;
        auto subIt = trees_.find(currentSubvolId_);
        if (subIt == trees_.end()) return false;

        std::string parentPath, dirName;
        splitPath(path, parentPath, dirName);

        uint64_t parentInode = resolvePath(parentPath, currentSubvolId_);
        if (parentInode == 0) return false;

        uint64_t ino = findChildInode(parentInode, dirName, currentSubvolId_);
        if (ino == 0) return false;

        auto& tree = subIt->second;
        auto it = tree.find(ino);
        if (it == tree.end() || !(it->second.item.mode & 0040000)) return false;

        if (!dirEntries_[currentSubvolId_][ino].empty()) {
            return false;
        }

        InodeRecord savedRec = it->second;
        auto savedParentEntries = dirEntries_[currentSubvolId_][parentInode];

        tree.erase(it);
        dirEntries_[currentSubvolId_].erase(ino);

        auto& entries = dirEntries_[currentSubvolId_][parentInode];
        entries.erase(std::remove_if(entries.begin(), entries.end(),
            [ino](const BtrfsDirEntry& e) { return e.inodeNumber == ino; }), entries.end());

        std::set<uint64_t> dirtySubvols = { currentSubvolId_ };
        std::vector<DiskRange> emptyTxRanges;
        if (!commitTransactionLocked(dirtySubvols, false, false, emptyTxRanges)) {
            tree[ino] = std::move(savedRec);
            dirEntries_[currentSubvolId_][ino] = {};
            dirEntries_[currentSubvolId_][parentInode] = std::move(savedParentEntries);
            return false;
        }
        return true;
    }

    bool renamePath(const std::string& oldPath, const std::string& newPath, bool replaceIfExists = false) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        auto subIt = trees_.find(currentSubvolId_);
        if (subIt == trees_.end()) return false;

        std::string oldParent, oldName, newParent, newName;
        splitPath(oldPath, oldParent, oldName);
        splitPath(newPath, newParent, newName);
        if (!isValidComponentName(oldName) || !isValidComponentName(newName)) return false;

        uint64_t oldParentIno = resolvePath(oldParent, currentSubvolId_);
        uint64_t newParentIno = resolvePath(newParent, currentSubvolId_);
        if (oldParentIno == 0 || newParentIno == 0) return false;

        auto& tree = subIt->second;
        auto newParentIt = tree.find(newParentIno);
        if (newParentIt == tree.end() || !(newParentIt->second.item.mode & 0040000)) return false;

        uint64_t targetIno = findChildInode(oldParentIno, oldName, currentSubvolId_);
        if (targetIno == 0 || targetIno == BTRFS_FIRST_FREE_OBJECTID) return false;

        auto targetIt = tree.find(targetIno);
        if (targetIt == tree.end()) return false;

        // Self-rename is a safe no-op
        if (oldParentIno == newParentIno && oldName == newName) {
            return true;
        }

        // Prevent moving a directory into itself or any of its descendants (subtree cycle)
        const bool targetIsDir = (targetIt->second.item.mode & 0040000) != 0;
        if (targetIsDir) {
            uint64_t walker = newParentIno;
            size_t depthGuard = tree.size() + 1;
            while (depthGuard-- > 0) {
                if (walker == targetIno) return false;
                if (walker == BTRFS_FIRST_FREE_OBJECTID) break;
                auto wIt = tree.find(walker);
                if (wIt == tree.end()) return false;
                if (wIt->second.parentInode == walker) break;
                walker = wIt->second.parentInode;
            }
        }

        // Check destination collision
        uint64_t existingDest = findChildInode(newParentIno, newName, currentSubvolId_);
        bool replacedExtents = false;
        std::pair<uint64_t, InodeRecord> savedReplaced{};
        bool didReplace = false;

        if (existingDest != 0) {
            if (existingDest == targetIno) return true;
            if (!replaceIfExists) return false;

            auto destIt = tree.find(existingDest);
            if (destIt != tree.end()) {
                if (destIt->second.item.mode & 0040000) {
                    return false; // Refuse replacing an existing directory
                }
                replacedExtents = !destIt->second.extents.empty();
                savedReplaced = { existingDest, destIt->second };
                didReplace = true;
            }
        }

        // Snapshot rollback state
        auto savedOldEntries = dirEntries_[currentSubvolId_][oldParentIno];
        auto savedNewEntries = dirEntries_[currentSubvolId_][newParentIno];
        std::string savedTargetName = targetIt->second.name;
        uint64_t savedTargetParent = targetIt->second.parentInode;

        if (didReplace) {
            tree.erase(existingDest);
            auto& destEntries = dirEntries_[currentSubvolId_][newParentIno];
            destEntries.erase(std::remove_if(destEntries.begin(), destEntries.end(),
                [existingDest](const BtrfsDirEntry& e) { return e.inodeNumber == existingDest; }), destEntries.end());
        }

        auto& oldEntries = dirEntries_[currentSubvolId_][oldParentIno];
        oldEntries.erase(std::remove_if(oldEntries.begin(), oldEntries.end(),
            [targetIno](const BtrfsDirEntry& e) { return e.inodeNumber == targetIno; }), oldEntries.end());

        auto& rec = tree[targetIno];
        rec.name = newName;
        rec.parentInode = newParentIno;

        BtrfsDirEntry entry;
        entry.name = newName;
        entry.inodeNumber = targetIno;
        entry.fileType = targetIsDir ? BTRFS_FT_DIR : BTRFS_FT_REG_FILE;
        entry.size = rec.item.size;
        dirEntries_[currentSubvolId_][newParentIno].push_back(entry);

        std::set<uint64_t> dirtySubvols = { currentSubvolId_ };
        std::vector<DiskRange> emptyTxRanges;
        if (!commitTransactionLocked(dirtySubvols, false, replacedExtents, emptyTxRanges)) {
            rec.name = savedTargetName;
            rec.parentInode = savedTargetParent;
            if (didReplace) {
                tree[savedReplaced.first] = std::move(savedReplaced.second);
            }
            dirEntries_[currentSubvolId_][oldParentIno] = std::move(savedOldEntries);
            dirEntries_[currentSubvolId_][newParentIno] = std::move(savedNewEntries);
            return false;
        }
        return true;
    }

    bool truncateFile(const std::string& path, uint64_t newSize) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        if (!device_) return false;
        if (sb_.total_bytes > 0 && newSize > sb_.total_bytes) return false;
        if (newSize > (256ULL * 1024ULL * 1024ULL)) return false;

        auto subIt = trees_.find(currentSubvolId_);
        if (subIt == trees_.end()) return false;

        uint64_t ino = resolvePath(path, currentSubvolId_);
        if (ino == 0) return false;

        auto& tree = subIt->second;
        auto it = tree.find(ino);
        if (it == tree.end() || (it->second.item.mode & 0040000)) return false;

        InodeRecord backupRec = it->second;
        auto backupCsums = csumMap_;
        uint64_t savedAllocCursor = allocCursor_;

        auto& rec = it->second;
        const uint32_t maxInline = computeMaxInlineSize(sb_.sectorsize, sb_.nodesize);
        const uint64_t chunkSize = computeExtentChunkSize(sb_.sectorsize);
        const uint64_t nextGen = sb_.generation + 1;

        std::vector<DiskRange> txAllocRanges;
        bool csumDirty = false;

        if (newSize == 0) {
            if (!rec.extents.empty()) csumDirty = true;
            rec.inlineData.clear();
            rec.extents.clear();
            rec.item.size = 0;
            rec.item.nbytes = 0;
        } else if (newSize <= maxInline) {
            if (!rec.extents.empty()) {
                // Demote regular extent prefix back into inline extent
                std::vector<uint8_t> buf(static_cast<size_t>(newSize), 0);
                auto extIt = rec.extents.find(0);
                if (extIt != rec.extents.end()) {
                    const uint64_t extDiskLen = extIt->second.disk_num_bytes;
                    size_t toRead = static_cast<size_t>(std::min<uint64_t>(newSize, extDiskLen));
                    if (toRead > 0 && !readVerifiedExtentSlice(extIt->second, 0, toRead, buf.data())) {
                        rec = std::move(backupRec);
                        csumMap_ = std::move(backupCsums);
                        allocCursor_ = savedAllocCursor;
                        return false;
                    }
                }
                rec.inlineData = std::move(buf);
                rec.extents.clear();
                csumDirty = true;
            } else {
                rec.inlineData.resize(static_cast<size_t>(newSize), 0);
            }
            rec.item.size = newSize;
            rec.item.nbytes = newSize;
        } else {
            // Resulting file is > maxInline (regular extents)
            if (!rec.inlineData.empty()) {
                // Promote existing inline data into Chunk 0
                BtrfsFileExtentItem newExt{};
                if (!writeCowDataExtent(rec.inlineData, nextGen, txAllocRanges, newExt)) {
                    rec = std::move(backupRec);
                    csumMap_ = std::move(backupCsums);
                    allocCursor_ = savedAllocCursor;
                    return false;
                }
                rec.inlineData.clear();
                rec.extents[0] = newExt;
                csumDirty = true;
            }

            // Drop all extents completely beyond newSize
            for (auto extIt = rec.extents.begin(); extIt != rec.extents.end();) {
                if (extIt->first >= newSize) {
                    extIt = rec.extents.erase(extIt);
                    csumDirty = true;
                } else {
                    ++extIt;
                }
            }

            // If shrinking into the middle of the tail chunk, rewrite tail chunk cleanly with zeroed tail
            if (newSize < backupRec.item.size) {
                uint64_t tailChunkOff = ((newSize - 1) / chunkSize) * chunkSize;
                uint64_t keepLen = newSize - tailChunkOff;
                auto tailIt = rec.extents.find(tailChunkOff);
                if (tailIt != rec.extents.end() && keepLen < tailIt->second.disk_num_bytes) {
                    std::vector<uint8_t> tailBuf(static_cast<size_t>(keepLen), 0);
                    if (!readVerifiedExtentSlice(tailIt->second, 0, static_cast<size_t>(keepLen), tailBuf.data())) {
                        rec = std::move(backupRec);
                        csumMap_ = std::move(backupCsums);
                        allocCursor_ = savedAllocCursor;
                        return false;
                    }
                    BtrfsFileExtentItem newTailExt{};
                    if (!writeCowDataExtent(tailBuf, nextGen, txAllocRanges, newTailExt)) {
                        rec = std::move(backupRec);
                        csumMap_ = std::move(backupCsums);
                        allocCursor_ = savedAllocCursor;
                        return false;
                    }
                    tailIt->second = newTailExt;
                    csumDirty = true;
                }
            }

            rec.item.size = newSize;
            rec.item.nbytes = computeInodeNBytes(rec);
        }

        int64_t sec = currentEpochSeconds();
        rec.item.transid = nextGen;
        rec.item.mtime.sec = sec;
        rec.item.ctime.sec = sec;

        uint64_t oldDirEntrySize = backupRec.item.size;
        for (auto& entry : dirEntries_[currentSubvolId_][rec.parentInode]) {
            if (entry.inodeNumber == ino) {
                oldDirEntrySize = entry.size;
                entry.size = newSize;
                break;
            }
        }

        std::set<uint64_t> dirtySubvols = { currentSubvolId_ };
        if (!commitTransactionLocked(dirtySubvols, false, csumDirty, txAllocRanges)) {
            rec = std::move(backupRec);
            csumMap_ = std::move(backupCsums);
            allocCursor_ = savedAllocCursor;
            for (auto& entry : dirEntries_[currentSubvolId_][rec.parentInode]) {
                if (entry.inodeNumber == ino) {
                    entry.size = oldDirEntrySize;
                    break;
                }
            }
            return false;
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // Real On-Disk Scrubbing & Self-Healing Repair
    // ------------------------------------------------------------------------
    bool scrub(BtrfsScrubReport& report) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        report = BtrfsScrubReport{};

        if (!device_) {
            report.errors.push_back("No underlying block device available.");
            return false;
        }

        // 1. Verify Primary Superblock at 0x10000
        BtrfsSuperBlock primarySb{};
        bool primaryReadOk = device_->read(BTRFS_SUPER_INFO_OFFSET, &primarySb, sizeof(primarySb));
        report.totalBlocksScanned += 1;
        report.totalBytesVerified += sizeof(BtrfsSuperBlock);

        if (!primaryReadOk) {
            report.checksumErrors++;
            report.superblockValid = false;
            report.errors.push_back("Failed to read primary superblock at 0x10000.");
        } else if (!validateSuperblockGeometry(primarySb) || primarySb.bytenr != BTRFS_SUPER_INFO_OFFSET) {
            report.checksumErrors++;
            report.superblockValid = false;
            report.errors.push_back("Invalid primary Btrfs superblock magic or geometry at 0x10000.");
        } else if (!verifySuperblockChecksum(primarySb)) {
            report.checksumErrors++;
            report.superblockValid = false;
            report.errors.push_back("Primary superblock CRC32C checksum mismatch at 0x10000.");
        } else {
            report.superblockValid = true;
        }

        // 2. Verify Backup Superblock (0x4000000 on >= 65 MiB volumes, else 0x20000)
        BtrfsSuperBlock backupSb{};
        bool backupValid = false;
        const uint64_t primaryTotalBytes = primarySb.total_bytes;
        const uint64_t devTotalBytes = device_->size();
        const uint64_t backupScopeBytes = report.superblockValid
            ? std::min<uint64_t>(primaryTotalBytes, devTotalBytes)
            : devTotalBytes;
        const uint64_t backupOff = selectBackupSuperblockOffset(backupScopeBytes);
        if (backupOff != 0) {
            bool backupReadOk = device_->read(backupOff, &backupSb, sizeof(backupSb));
            report.totalBlocksScanned += 1;
            report.totalBytesVerified += sizeof(BtrfsSuperBlock);

            if (!backupReadOk) {
                report.checksumErrors++;
                report.errors.push_back("Failed to read backup superblock at " + hexAddr(backupOff) + ".");
            } else if (!validateSuperblockGeometry(backupSb) || backupSb.bytenr != backupOff) {
                report.checksumErrors++;
                report.errors.push_back("Invalid backup superblock magic or geometry at " + hexAddr(backupOff) + ".");
            } else if (!verifySuperblockChecksum(backupSb)) {
                report.checksumErrors++;
                report.errors.push_back("Backup superblock CRC32C checksum mismatch at " + hexAddr(backupOff) + ".");
            } else {
                backupValid = true;
            }
        }

        // Choose valid superblock geometry to traverse on-disk B-trees
        BtrfsSuperBlock activeSb{};
        bool haveActiveSb = false;
        if (report.superblockValid) {
            activeSb = primarySb;
            haveActiveSb = true;
        } else if (backupValid) {
            activeSb = backupSb;
            haveActiveSb = true;
        } else if (validateSuperblockGeometry(sb_) && sb_.root != 0) {
            activeSb = sb_;
            haveActiveSb = true;
        }

        if (!haveActiveSb || activeSb.root == 0) {
            report.treeRootsValid = false;
            return false;
        }

        bool allTreesValid = true;

        // 3. Bootstrap Chunk Map from sys_chunk_array & Scrub Chunk Tree
        std::map<uint64_t, ChunkMapping> activeChunks;
        if (activeSb.sys_chunk_array_size > 0) {
            if (!parseSysChunkArray(activeSb, activeChunks)) {
                allTreesValid = false;
                report.checksumErrors++;
                report.errors.push_back("Malformed sys_chunk_array in Btrfs superblock.");
            }
        }

        if (activeSb.chunk_root != 0) {
            std::vector<BTreeItemPair> chunkItems;
            std::unordered_set<uint64_t> visited;
            if (!scrubBTree(activeSb, activeChunks, activeSb.chunk_root, BTRFS_CHUNK_TREE_OBJECTID,
                            activeSb.chunk_root_level, chunkItems, report, visited)) {
                allTreesValid = false;
            } else if (!parseChunkTreeItems(chunkItems, activeChunks)) {
                allTreesValid = false;
                report.checksumErrors++;
                report.errors.push_back("Malformed CHUNK_ITEM record in Chunk Tree.");
            }
        }

        // 4. Scrub Root Tree
        std::vector<BTreeItemPair> rootItems;
        {
            std::unordered_set<uint64_t> visited;
            if (!scrubBTree(activeSb, activeChunks, activeSb.root, BTRFS_ROOT_TREE_OBJECTID,
                            activeSb.root_level, rootItems, report, visited)) {
                allTreesValid = false;
            }
        }

        // Collect referenced tree roots from Root Tree
        TreeRootLoc extentRoot{};
        TreeRootLoc csumRoot{};
        bool hasExtentRoot = false;
        bool hasCsumRoot = false;
        std::map<uint64_t, TreeRootLoc> subvolTreeRoots;

        for (const auto& [key, payload] : rootItems) {
            const uint64_t keyObj = key.objectid;
            if (key.type == BTRFS_ROOT_ITEM_KEY) {
                BtrfsRootItem ri{};
                if (!parseRootItemPayload(payload, ri)) continue;
                const uint64_t riBytenr = ri.bytenr;
                const uint8_t riLevel = ri.level;
                if (keyObj == BTRFS_EXTENT_TREE_OBJECTID) {
                    extentRoot = { riBytenr, riLevel };
                    hasExtentRoot = true;
                } else if (keyObj == BTRFS_CSUM_TREE_OBJECTID) {
                    csumRoot = { riBytenr, riLevel };
                    hasCsumRoot = true;
                } else if (isSubvolumeObjectId(keyObj)) {
                    subvolTreeRoots[keyObj] = { riBytenr, riLevel };
                }
            }
        }

        // 5. Scrub Extent Tree
        if (hasExtentRoot) {
            std::vector<BTreeItemPair> extentItems;
            std::unordered_set<uint64_t> visited;
            if (!scrubBTree(activeSb, activeChunks, extentRoot.bytenr, BTRFS_EXTENT_TREE_OBJECTID,
                            extentRoot.level, extentItems, report, visited)) {
                allTreesValid = false;
            }
        }

        // 6. Scrub CSUM Tree & build on-disk sector checksum table
        std::map<uint64_t, uint32_t> diskCsums;
        if (hasCsumRoot) {
            std::vector<BTreeItemPair> csumItems;
            std::unordered_set<uint64_t> visited;
            if (!scrubBTree(activeSb, activeChunks, csumRoot.bytenr, BTRFS_CSUM_TREE_OBJECTID,
                            csumRoot.level, csumItems, report, visited)) {
                allTreesValid = false;
            }
            if (!parseCsumTreeItems(activeSb, csumItems, diskCsums)) {
                allTreesValid = false;
                report.checksumErrors++;
                report.errors.push_back("Malformed CSUM tree item payload.");
            }
        }

        // 7. Scrub every Subvolume & Snapshot FS Tree and collect all regular file data extents
        std::set<std::pair<uint64_t, uint64_t>> uniqueDataExtents;
        for (const auto& [subId, rootLoc] : subvolTreeRoots) {
            std::vector<BTreeItemPair> fsItems;
            std::unordered_set<uint64_t> visited;
            if (!scrubBTree(activeSb, activeChunks, rootLoc.bytenr, subId, rootLoc.level, fsItems, report, visited)) {
                allTreesValid = false;
            }
            for (const auto& [key, payload] : fsItems) {
                if (key.type == BTRFS_EXTENT_DATA_KEY && payload.size() == sizeof(BtrfsFileExtentItem)) {
                    uint8_t extType = payload[offsetof(BtrfsFileExtentItem, type)];
                    if (extType == BTRFS_FILE_EXTENT_REG) {
                        BtrfsFileExtentItem ext{};
                        std::memcpy(&ext, payload.data(), sizeof(ext));
                        const uint64_t dByte = ext.disk_bytenr;
                        const uint64_t dLen = ext.disk_num_bytes;
                        if (dByte == 0 && dLen == 0) {
                            continue; // Sparse hole descriptor
                        }
                        if (!validateRegularExtentBounds(activeSb, activeChunks, ext)) {
                            allTreesValid = false;
                            report.checksumErrors++;
                            report.errors.push_back("Out-of-bounds regular extent descriptor at " + hexAddr(dByte) + ".");
                        } else {
                            uniqueDataExtents.insert({ dByte, dLen });
                        }
                    }
                }
            }
        }

        report.treeRootsValid = allTreesValid;

        // 8. Read & CRC32C-verify EVERY regular file data extent on disk (sector-by-sector)
        const uint32_t sectorSize = activeSb.sectorsize;
        std::vector<uint8_t> sectorBuf(sectorSize);
        for (const auto& [diskBytenr, diskNumBytes] : uniqueDataExtents) {
            for (uint64_t rel = 0; rel < diskNumBytes; rel += sectorSize) {
                uint64_t sectorAddr = diskBytenr + rel;
                report.totalBlocksScanned += 1;
                report.totalBytesVerified += sectorSize;

                auto csumIt = diskCsums.find(sectorAddr);
                if (csumIt == diskCsums.end()) {
                    report.checksumErrors++;
                    report.errors.push_back("Missing CRC32C checksum entry for data sector at " + hexAddr(sectorAddr) + ".");
                    continue;
                }

                bool csumMismatch = false;
                if (!readLogicalSectorWithCsum(activeSb, activeChunks, sectorAddr, csumIt->second, true,
                                               sectorBuf.data(), csumMismatch)) {
                    report.checksumErrors++;
                    if (csumMismatch) {
                        report.errors.push_back("Data extent CRC32C bit-rot detected at " + hexAddr(sectorAddr) + ".");
                    } else {
                        report.errors.push_back("Failed to read data extent sector at " + hexAddr(sectorAddr) + ".");
                    }
                }
            }
        }

        return report.checksumErrors == 0 && report.superblockValid && report.treeRootsValid;
    }

    bool repair(BtrfsScrubReport& report) {
        std::lock_guard<std::mutex> lock(fsMutex_);
        report = BtrfsScrubReport{};
        if (!device_) {
            report.errors.push_back("No underlying block device available.");
            return false;
        }

        // Check if primary superblock is valid
        BtrfsSuperBlock primarySb{};
        const bool primaryOk = readValidSuperblockAt(BTRFS_SUPER_INFO_OFFSET, primarySb);
        const uint64_t backupOff = selectBackupSuperblockOffset(device_->size());

        if (primaryOk && verifyTreeRootReachable(primarySb)) {
            sb_ = primarySb;
            report.superblockValid = true;

            // Also repair a damaged backup superblock from the verified primary if needed
            if (backupOff != 0) {
                BtrfsSuperBlock backupCheck{};
                if (!readValidSuperblockAt(backupOff, backupCheck) || !verifyTreeRootReachable(backupCheck)) {
                    BtrfsSuperBlock repairedBackup = primarySb;
                    repairedBackup.bytenr = backupOff;
                    stampSuperblockChecksum(repairedBackup);
                    if (device_->write(backupOff, &repairedBackup, sizeof(repairedBackup))) {
                        device_->flush();
                        report.tornWritesFixed += 1;
                    }
                }
            }

            report.treeRootsValid = true;
            return true;
        }

        // Primary superblock is corrupt or points to unreachable tree roots:
        // NEVER stamp a fresh CRC onto corrupt bytes! Restore strictly from a verified backup mirror.
        const uint64_t backupOffsets[] = { BTRFS_SUPER_BACKUP1_OFFSET, BTRFS_SUPER_BACKUP_SMALL_OFF };
        for (uint64_t candidateOff : backupOffsets) {
            BtrfsSuperBlock backupSb{};
            if (readValidSuperblockAt(candidateOff, backupSb)) {
                BtrfsSuperBlock restored = backupSb;
                restored.bytenr = BTRFS_SUPER_INFO_OFFSET;
                stampSuperblockChecksum(restored);
                if (!verifyTreeRootReachable(restored)) {
                    continue;
                }
                if (!device_->write(BTRFS_SUPER_INFO_OFFSET, &restored, sizeof(restored))) {
                    report.errors.push_back("Failed to write restored primary superblock.");
                    return false;
                }
                device_->flush();
                sb_ = restored;
                report.tornWritesFixed = 1;
                report.superblockValid = true;
                report.treeRootsValid = true;
                return true;
            }
        }

        report.superblockValid = false;
        report.treeRootsValid = false;
        report.errors.push_back("Primary superblock is corrupt and no valid backup superblock was found.");
        return false;
    }

    // Corrupt primary superblock intentionally for self-healing repair testing (leaves backup intact)
    void corruptSuperblockForTesting() {
        std::lock_guard<std::mutex> lock(fsMutex_);
        BtrfsSuperBlock badSb = sb_;
        uint32_t bogusCrc = 0xDEADBEEF;
        std::memcpy(badSb.csum, &bogusCrc, sizeof(uint32_t));
        device_->write(BTRFS_SUPER_INFO_OFFSET, &badSb, sizeof(badSb));
        device_->flush();
    }

private:
    static int64_t currentEpochSeconds() {
        auto now = std::chrono::system_clock::now().time_since_epoch();
        return std::chrono::duration_cast<std::chrono::seconds>(now).count();
    }

    static std::string hexAddr(uint64_t addr) {
        std::ostringstream oss;
        oss << "0x" << std::hex << addr;
        return oss.str();
    }

    static uint64_t alignUp(uint64_t v, uint64_t align) noexcept {
        if (align <= 1) return v;
        uint64_t rem = v % align;
        if (rem == 0) return v;
        uint64_t add = align - rem;
        return (v > UINT64_MAX - add) ? UINT64_MAX : (v + add);
    }

    static bool isValidComponentName(const std::string& name) noexcept {
        if (name.empty() || name.size() > BTRFS_MAX_NAME_LEN) return false;
        if (name == "." || name == "..") return false;
        if (name.find('/') != std::string::npos || name.find('\0') != std::string::npos) return false;
        return true;
    }

    static bool hasCanonicalBackup1(uint64_t devBytes) noexcept {
        return devBytes >= (BTRFS_SUPER_BACKUP1_OFFSET + sizeof(BtrfsSuperBlock));
    }

    static uint64_t selectBackupSuperblockOffset(uint64_t devBytes) noexcept {
        if (hasCanonicalBackup1(devBytes)) {
            return BTRFS_SUPER_BACKUP1_OFFSET;
        }
        if (devBytes >= BTRFS_SUPER_BACKUP_SMALL_OFF + sizeof(BtrfsSuperBlock)) {
            return BTRFS_SUPER_BACKUP_SMALL_OFF;
        }
        return 0;
    }

    static uint32_t computeMaxInlineSize(uint32_t sectorSize, uint32_t nodeSize) noexcept {
        uint32_t overhead = static_cast<uint32_t>(sizeof(BtrfsHeader) + sizeof(BtrfsItem) + BTRFS_FILE_EXTENT_INLINE_DATA_START);
        uint32_t maxByLeaf = (nodeSize > overhead + 64U) ? ((nodeSize - overhead) / 4U) : 64U;
        uint32_t maxBySector = std::max<uint32_t>(64U, sectorSize / 2U);
        return std::min({ 2048U, maxBySector, maxByLeaf });
    }

    static uint64_t computeExtentChunkSize(uint32_t sectorSize) noexcept {
        return std::max<uint64_t>(32768ULL, static_cast<uint64_t>(sectorSize));
    }

    static uint64_t computeInodeNBytes(const InodeRecord& rec) noexcept {
        if (rec.extents.empty()) {
            return rec.inlineData.size();
        }
        uint64_t total = 0;
        for (const auto& [off, ext] : rec.extents) {
            (void)off;
            total += ext.disk_num_bytes;
        }
        return total;
    }

    static void generateUuid(uint8_t out[16]) {
        std::random_device rd;
        uint64_t s1 = (static_cast<uint64_t>(rd()) << 32) ^ static_cast<uint64_t>(rd());
        uint64_t s2 = static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count()) ^
                      (static_cast<uint64_t>(rd()) << 17);
        if (s1 == 0 && s2 == 0) {
            s1 = 0x544954414E425452ULL;
            s2 = 0x4653563130303031ULL;
        }
        std::memcpy(out, &s1, 8);
        std::memcpy(out + 8, &s2, 8);
        // Set RFC 4122 version 4 & variant bits
        out[6] = static_cast<uint8_t>((out[6] & 0x0FU) | 0x40U);
        out[8] = static_cast<uint8_t>((out[8] & 0x3FU) | 0x80U);
    }

    static void stampSuperblockChecksum(BtrfsSuperBlock& sb) noexcept {
        std::memset(sb.csum, 0, BTRFS_CSUM_SIZE);
        const uint8_t* sbData = reinterpret_cast<const uint8_t*>(&sb);
        uint32_t crc = Crc32c::Calculate(sbData + 0x20, sizeof(BtrfsSuperBlock) - 0x20);
        std::memcpy(sb.csum, &crc, sizeof(uint32_t));
    }

    bool readValidSuperblockAt(uint64_t offset, BtrfsSuperBlock& outSb) const {
        if (!device_) return false;
        if (offset + sizeof(BtrfsSuperBlock) > device_->size()) return false;
        BtrfsSuperBlock candidate{};
        if (!device_->read(offset, &candidate, sizeof(candidate))) return false;
        if (!validateSuperblockGeometry(candidate)) return false;
        if (candidate.bytenr != offset) return false;
        if (!verifySuperblockChecksum(candidate)) return false;
        outSb = candidate;
        return true;
    }

    static bool isSubvolumeObjectId(uint64_t objId) noexcept {
        return objId == BTRFS_FS_TREE_OBJECTID ||
               (objId >= BTRFS_FIRST_FREE_OBJECTID && objId <= BTRFS_LAST_FREE_OBJECTID);
    }

    static const uint8_t* expectedNodeFsid(const BtrfsSuperBlock& sb) noexcept {
        const uint64_t incompat = sb.incompat_flags;
        if ((incompat & BTRFS_FEATURE_INCOMPAT_METADATA_UUID) != 0) {
            return sb.reserved; // metadata_uuid occupies bytes 0..15 of reserved (offset 0x23B)
        }
        return sb.fsid;
    }

    static bool isAcceptableTreeOwner(uint64_t actualOwner, uint64_t expectedOwner) noexcept {
        if (actualOwner == expectedOwner) return true;
        // Linux Btrfs snapshots can share tree nodes owned by their parent subvolume
        if (isSubvolumeObjectId(expectedOwner) && isSubvolumeObjectId(actualOwner)) {
            return true;
        }
        return false;
    }

    static bool parseRootItemPayload(const std::vector<uint8_t>& payload, BtrfsRootItem& outRi) noexcept {
        outRi = BtrfsRootItem{};
        if (payload.size() == sizeof(BtrfsRootItem)) {
            std::memcpy(&outRi, payload.data(), sizeof(BtrfsRootItem));
            return true;
        }
        if (payload.size() == BTRFS_ROOT_ITEM_V1_SIZE) {
            std::memcpy(static_cast<void*>(&outRi), payload.data(), BTRFS_ROOT_ITEM_V1_SIZE);
            return true;
        }
        return false;
    }

    static bool parseChunkRecord(uint64_t logicalStart, const uint8_t* data, size_t len, ChunkMapping& outChunk) {
        if (!data || len < sizeof(BtrfsChunkHeader)) return false;
        BtrfsChunkHeader hdr{};
        std::memcpy(&hdr, data, sizeof(hdr));
        const uint16_t numStripes = hdr.num_stripes;
        if (numStripes == 0 || hdr.length == 0 || logicalStart > UINT64_MAX - hdr.length) return false;
        const size_t needed = sizeof(BtrfsChunkHeader) + static_cast<size_t>(numStripes) * sizeof(BtrfsStripe);
        if (len < needed) return false;

        ChunkMapping cm{};
        cm.logicalStart = logicalStart;
        cm.length = hdr.length;
        cm.type = hdr.type;
        cm.stripeLen = hdr.stripe_len;
        cm.stripes.reserve(numStripes);

        for (uint16_t i = 0; i < numStripes; ++i) {
            BtrfsStripe stripe{};
            std::memcpy(&stripe, data + sizeof(BtrfsChunkHeader) + static_cast<size_t>(i) * sizeof(BtrfsStripe),
                        sizeof(stripe));
            ChunkStripeEntry entry{};
            entry.devid = stripe.devid;
            entry.physOffset = stripe.offset;
            cm.stripes.push_back(entry);
        }
        outChunk = std::move(cm);
        return true;
    }

    static bool parseSysChunkArray(const BtrfsSuperBlock& sb, std::map<uint64_t, ChunkMapping>& outChunks) {
        const uint32_t arraySize = sb.sys_chunk_array_size;
        if (arraySize == 0) return true;
        if (arraySize > sizeof(sb.sys_chunk_array)) return false;

        size_t pos = 0;
        while (pos < arraySize) {
            if (arraySize - pos < sizeof(BtrfsDiskKey) + sizeof(BtrfsChunkHeader)) {
                return false;
            }
            BtrfsDiskKey key{};
            std::memcpy(&key, sb.sys_chunk_array + pos, sizeof(key));
            pos += sizeof(key);
            if (key.type != BTRFS_CHUNK_ITEM_KEY) {
                return false;
            }
            BtrfsChunkHeader hdr{};
            std::memcpy(&hdr, sb.sys_chunk_array + pos, sizeof(hdr));
            const uint16_t numStripes = hdr.num_stripes;
            if (numStripes == 0) return false;
            const size_t chunkBytes = sizeof(BtrfsChunkHeader) + static_cast<size_t>(numStripes) * sizeof(BtrfsStripe);
            if (chunkBytes > arraySize - pos) return false;

            const uint64_t logicalStart = key.offset;
            ChunkMapping cm{};
            if (!parseChunkRecord(logicalStart, sb.sys_chunk_array + pos, chunkBytes, cm)) {
                return false;
            }
            outChunks[logicalStart] = std::move(cm);
            pos += chunkBytes;
        }
        return true;
    }

    static bool parseChunkTreeItems(const std::vector<BTreeItemPair>& items,
                                    std::map<uint64_t, ChunkMapping>& outChunks) {
        for (const auto& [key, payload] : items) {
            if (key.type == BTRFS_CHUNK_ITEM_KEY) {
                const uint64_t logicalStart = key.offset;
                ChunkMapping cm{};
                if (!parseChunkRecord(logicalStart, payload.data(), payload.size(), cm)) {
                    return false;
                }
                outChunks[logicalStart] = std::move(cm);
            }
        }
        return true;
    }

    bool resolveLogicalSpan(const BtrfsSuperBlock& sb, const std::map<uint64_t, ChunkMapping>& chunks,
                            uint64_t logicalAddr, uint64_t length,
                            std::vector<uint64_t>& outPhysCandidates) const {
        outPhysCandidates.clear();
        if (!device_ || length == 0) return false;
        const uint64_t devSize = device_->size();
        const uint64_t sbTotal = sb.total_bytes;

        if (chunks.empty()) {
            const uint64_t devLimit = std::min<uint64_t>(sbTotal, devSize);
            if (logicalAddr < BTRFS_DATA_REGION_START || logicalAddr > devLimit || length > devLimit - logicalAddr) {
                return false;
            }
            outPhysCandidates.push_back(logicalAddr);
            return true;
        }

        auto it = chunks.upper_bound(logicalAddr);
        if (it == chunks.begin()) return false;
        --it;
        const ChunkMapping& cm = it->second;
        if (logicalAddr < cm.logicalStart) return false;
        const uint64_t rel = logicalAddr - cm.logicalStart;
        if (rel > cm.length || length > cm.length - rel) return false;

        const uint64_t targetDevid = sb.dev_item.devid;
        const uint64_t minPhys = BTRFS_SUPER_INFO_OFFSET + sizeof(BtrfsSuperBlock);
        const bool isMirrorOrSingle = (cm.stripes.size() == 1) ||
            ((cm.type & (BTRFS_BLOCK_GROUP_DUP | BTRFS_BLOCK_GROUP_RAID1 |
                         BTRFS_BLOCK_GROUP_RAID1C3 | BTRFS_BLOCK_GROUP_RAID1C4)) != 0);

        if (isMirrorOrSingle) {
            for (const auto& stripe : cm.stripes) {
                if (targetDevid == 0 || stripe.devid == targetDevid) {
                    if (rel <= UINT64_MAX - stripe.physOffset) {
                        const uint64_t phys = stripe.physOffset + rel;
                        if (phys >= minPhys && phys <= devSize && length <= devSize - phys) {
                            outPhysCandidates.push_back(phys);
                        }
                    }
                }
            }
        } else if ((cm.type & BTRFS_BLOCK_GROUP_RAID0) != 0 && cm.stripeLen > 0 && !cm.stripes.empty()) {
            const uint64_t stripeIdx = rel / cm.stripeLen;
            const uint64_t inStripe = rel % cm.stripeLen;
            if (inStripe <= cm.stripeLen && length <= cm.stripeLen - inStripe) {
                const size_t s = static_cast<size_t>(stripeIdx % cm.stripes.size());
                const uint64_t stripeRow = stripeIdx / cm.stripes.size();
                const auto& stripe = cm.stripes[s];
                if (targetDevid == 0 || stripe.devid == targetDevid) {
                    const uint64_t rowOff = stripeRow * cm.stripeLen + inStripe;
                    if (rowOff <= UINT64_MAX - stripe.physOffset) {
                        const uint64_t phys = stripe.physOffset + rowOff;
                        if (phys >= minPhys && phys <= devSize && length <= devSize - phys) {
                            outPhysCandidates.push_back(phys);
                        }
                    }
                }
            }
        }
        return !outPhysCandidates.empty();
    }

    bool readVerifiedMetadataNode(const BtrfsSuperBlock& sb, const std::map<uint64_t, ChunkMapping>& chunks,
                                  uint64_t logicalBytenr, std::vector<uint8_t>& outBuf,
                                  bool& outBoundsOk, bool& outReadOk) const {
        outBoundsOk = false;
        outReadOk = false;
        const uint32_t nodeSize = sb.nodesize;
        std::vector<uint64_t> physCandidates;
        if (!resolveLogicalSpan(sb, chunks, logicalBytenr, nodeSize, physCandidates)) {
            return false;
        }
        outBoundsOk = true;
        outBuf.resize(nodeSize);
        std::vector<uint8_t> candidateBuf(nodeSize);
        bool savedFirst = false;

        for (uint64_t physOff : physCandidates) {
            if (!device_->read(physOff, candidateBuf.data(), nodeSize)) {
                continue;
            }
            outReadOk = true;
            if (!savedFirst) {
                outBuf = candidateBuf;
                savedFirst = true;
            }
            if (verifyNodeChecksum(candidateBuf.data(), nodeSize)) {
                outBuf = std::move(candidateBuf);
                return true;
            }
        }
        return false;
    }

    bool readLogicalSectorWithCsum(const BtrfsSuperBlock& sb, const std::map<uint64_t, ChunkMapping>& chunks,
                                   uint64_t logicalSectorAddr, uint32_t expectedCrc, bool checkCsum,
                                   uint8_t* outBuf, bool& outCsumMismatch) const {
        outCsumMismatch = false;
        const uint32_t sectorSize = sb.sectorsize;
        std::vector<uint64_t> physCandidates;
        if (!resolveLogicalSpan(sb, chunks, logicalSectorAddr, sectorSize, physCandidates)) {
            return false;
        }
        std::vector<uint8_t> candBuf(sectorSize);
        bool anyReadOk = false;
        for (uint64_t physOff : physCandidates) {
            if (!device_->read(physOff, candBuf.data(), sectorSize)) {
                continue;
            }
            anyReadOk = true;
            if (!checkCsum) {
                std::memcpy(outBuf, candBuf.data(), sectorSize);
                return true;
            }
            uint32_t actualCrc = Crc32c::Calculate(candBuf.data(), sectorSize);
            if (actualCrc == expectedCrc) {
                std::memcpy(outBuf, candBuf.data(), sectorSize);
                return true;
            }
        }
        if (anyReadOk && checkCsum) {
            outCsumMismatch = true;
        }
        return false;
    }

    bool validateRegularExtentBounds(const BtrfsSuperBlock& sb, const std::map<uint64_t, ChunkMapping>& chunks,
                                     const BtrfsFileExtentItem& ext) const {
        const uint8_t extType = ext.type;
        if (extType == BTRFS_FILE_EXTENT_PREALLOC) {
            return true;
        }
        if (extType != BTRFS_FILE_EXTENT_REG) return false;
        const uint64_t dByte = ext.disk_bytenr;
        const uint64_t dLen = ext.disk_num_bytes;
        if (dByte == 0 && dLen == 0) {
            return true; // Explicit sparse hole descriptor
        }
        const uint32_t sectorSize = sb.sectorsize;
        if (dLen == 0 || (dLen % sectorSize) != 0) return false;
        if ((dByte % sectorSize) != 0) return false;
        if (dByte > UINT64_MAX - dLen) return false;
        if (ext.compression == 0 && ext.offset > dLen) return false;
        std::vector<uint64_t> physCandidates;
        return resolveLogicalSpan(sb, chunks, dByte, dLen, physCandidates);
    }

    static std::vector<DiskRange> mergeRanges(std::vector<DiskRange> ranges) {
        if (ranges.empty()) return {};
        std::sort(ranges.begin(), ranges.end());
        std::vector<DiskRange> merged;
        merged.reserve(ranges.size());
        for (const auto& r : ranges) {
            if (r.end <= r.start) continue;
            if (merged.empty() || r.start > merged.back().end) {
                merged.push_back(r);
            } else if (r.end > merged.back().end) {
                merged.back().end = r.end;
            }
        }
        return merged;
    }

    std::vector<DiskRange> buildReservedRanges() const {
        uint64_t guardSize = std::max<uint64_t>(0x10000ULL, sb_.nodesize ? sb_.nodesize : BTRFS_DEFAULT_NODE_SIZE);
        std::vector<DiskRange> res;
        res.push_back({ 0, BTRFS_DATA_REGION_START });
        res.push_back({ BTRFS_SUPER_BACKUP1_OFFSET, BTRFS_SUPER_BACKUP1_OFFSET + guardSize });
        res.push_back({ BTRFS_SUPER_BACKUP2_OFFSET, BTRFS_SUPER_BACKUP2_OFFSET + guardSize });
        return res;
    }

    bool allocateSpaceLocked(uint64_t length, uint64_t alignment,
                             std::vector<DiskRange>& txAllocRanges, uint64_t& outOffset) {
        const uint64_t sbTotal = sb_.total_bytes;
        if (length == 0 || sbTotal <= BTRFS_DATA_REGION_START) return false;
        const uint64_t limit = std::min<uint64_t>(sbTotal, device_->size());
        if (length > limit) return false;

        std::vector<DiskRange> busy = buildReservedRanges();
        busy.insert(busy.end(), committedLiveRanges_.begin(), committedLiveRanges_.end());
        busy.insert(busy.end(), txAllocRanges.begin(), txAllocRanges.end());
        busy = mergeRanges(std::move(busy));

        auto searchPass = [&](uint64_t startPos, uint64_t endLimit, uint64_t& found) -> bool {
            uint64_t cand = alignUp(std::max<uint64_t>(startPos, BTRFS_DATA_REGION_START), alignment);
            auto it = std::lower_bound(busy.begin(), busy.end(), cand,
                [](const DiskRange& r, uint64_t pos) { return r.end <= pos; });

            while (cand <= endLimit && length <= endLimit - cand) {
                while (it != busy.end() && it->end <= cand) {
                    ++it;
                }
                if (it == busy.end() || cand + length <= it->start) {
                    found = cand;
                    return true;
                }
                if (it->end >= endLimit) break;
                uint64_t nextCand = alignUp(it->end, alignment);
                if (nextCand <= cand) break;
                cand = nextCand;
            }
            return false;
        };

        uint64_t chosen = 0;
        if (!searchPass(allocCursor_, limit, chosen)) {
            if (!searchPass(BTRFS_DATA_REGION_START, limit, chosen)) {
                return false;
            }
        }

        outOffset = chosen;
        txAllocRanges.push_back({ chosen, chosen + length });
        allocCursor_ = chosen + length;
        if (allocCursor_ >= limit) {
            allocCursor_ = BTRFS_DATA_REGION_START;
        }
        return true;
    }

    bool writeCowDataExtent(const std::vector<uint8_t>& logicalBytes, uint64_t txGen,
                            std::vector<DiskRange>& txAllocRanges, BtrfsFileExtentItem& outExt) {
        if (!device_ || logicalBytes.empty()) return false;
        const uint32_t sectorSize = sb_.sectorsize;
        const uint64_t diskNumBytes = alignUp(logicalBytes.size(), sectorSize);

        uint64_t diskBytenr = 0;
        if (!allocateSpaceLocked(diskNumBytes, sectorSize, txAllocRanges, diskBytenr)) {
            return false;
        }

        std::vector<uint8_t> diskBuf(static_cast<size_t>(diskNumBytes), 0);
        std::memcpy(diskBuf.data(), logicalBytes.data(), logicalBytes.size());

        if (!device_->write(diskBytenr, diskBuf.data(), diskBuf.size())) {
            return false;
        }

        // Compute and stage per-sector Castagnoli CRC32C checksums
        for (uint64_t rel = 0; rel < diskNumBytes; rel += sectorSize) {
            uint32_t crc = Crc32c::Calculate(diskBuf.data() + rel, sectorSize);
            csumMap_[diskBytenr + rel] = crc;
        }

        outExt = BtrfsFileExtentItem{};
        outExt.generation = txGen;
        outExt.ram_bytes = diskNumBytes;
        outExt.compression = 0;
        outExt.encryption = 0;
        outExt.other_encoding = 0;
        outExt.type = BTRFS_FILE_EXTENT_REG;
        outExt.disk_bytenr = diskBytenr;
        outExt.disk_num_bytes = diskNumBytes;
        outExt.offset = 0;
        outExt.num_bytes = diskNumBytes;
        return true;
    }

    bool readVerifiedExtentSlice(const BtrfsFileExtentItem& ext, uint64_t relOffset,
                                 size_t length, uint8_t* outBuf) const {
        if (!device_ || length == 0) return true;
        const uint64_t dByte = ext.disk_bytenr;
        const uint64_t dLen = ext.disk_num_bytes;
        if (relOffset > dLen || length > dLen - relOffset) return false;

        const uint32_t sectorSize = sb_.sectorsize;
        const uint64_t firstSectorRel = (relOffset / sectorSize) * sectorSize;
        const uint64_t lastSectorEndRel = alignUp(relOffset + length, sectorSize);
        const uint64_t readBytes = lastSectorEndRel - firstSectorRel;

        std::vector<uint8_t> rawBuf(static_cast<size_t>(readBytes));

        // Read & verify Castagnoli CRC32C on every logical sector (with Chunk Tree logical->physical translation)
        for (uint64_t off = 0; off < readBytes; off += sectorSize) {
            const uint64_t logicalSectorAddr = dByte + firstSectorRel + off;
            auto it = csumMap_.find(logicalSectorAddr);
            if (it == csumMap_.end()) {
                return false;
            }
            bool csumMismatch = false;
            if (!readLogicalSectorWithCsum(sb_, chunkMap_, logicalSectorAddr, it->second, true,
                                           rawBuf.data() + off, csumMismatch)) {
                return false;
            }
        }

        std::memcpy(outBuf, rawBuf.data() + (relOffset - firstSectorRel), length);
        return true;
    }

    // ------------------------------------------------------------------------
    // Authentic Multi-Level Btrfs B-Tree Serialization & Verification
    // ------------------------------------------------------------------------
    bool writeBTreeLocked(std::vector<BTreeItemPair>& items, uint64_t owner, uint64_t txGen,
                          std::vector<DiskRange>& txAllocRanges,
                          TreeRootLoc& outRoot, std::vector<uint64_t>& outNodeAddrs) {
        outNodeAddrs.clear();
        const uint32_t nodeSize = sb_.nodesize;
        const uint32_t leafDataCap = nodeSize - static_cast<uint32_t>(sizeof(BtrfsHeader));

        std::sort(items.begin(), items.end(),
            [](const BTreeItemPair& a, const BTreeItemPair& b) { return a.first < b.first; });

        // Partition items into Leaf (level 0) nodes
        struct LeafSpan {
            size_t begin{0};
            size_t end{0};
        };
        std::vector<LeafSpan> leafSpans;
        if (items.empty()) {
            leafSpans.push_back({ 0, 0 });
        } else {
            size_t idx = 0;
            while (idx < items.size()) {
                size_t spanStart = idx;
                uint32_t usedBytes = 0;
                while (idx < items.size()) {
                    uint64_t itemCost = sizeof(BtrfsItem) + items[idx].second.size();
                    if (itemCost > leafDataCap) {
                        return false; // Single item exceeds node capacity
                    }
                    if (idx > spanStart && usedBytes + itemCost > leafDataCap) {
                        break;
                    }
                    usedBytes += static_cast<uint32_t>(itemCost);
                    ++idx;
                }
                leafSpans.push_back({ spanStart, idx });
            }
        }

        std::vector<BtrfsKeyPtr> levelPtrs;
        levelPtrs.reserve(leafSpans.size());
        std::vector<uint8_t> nodeBuf(nodeSize);

        for (const auto& span : leafSpans) {
            uint64_t leafBytenr = 0;
            if (!allocateSpaceLocked(nodeSize, nodeSize, txAllocRanges, leafBytenr)) {
                return false;
            }

            std::fill(nodeBuf.begin(), nodeBuf.end(), 0);
            uint32_t count = static_cast<uint32_t>(span.end - span.begin);
            uint32_t dataCursor = leafDataCap;

            for (uint32_t i = 0; i < count; ++i) {
                const auto& [key, payload] = items[span.begin + i];
                dataCursor -= static_cast<uint32_t>(payload.size());

                BtrfsItem diskItem{};
                diskItem.key = key;
                diskItem.offset = dataCursor;
                diskItem.size = static_cast<uint32_t>(payload.size());

                std::memcpy(nodeBuf.data() + sizeof(BtrfsHeader) + static_cast<size_t>(i) * sizeof(BtrfsItem),
                            &diskItem, sizeof(diskItem));
                if (!payload.empty()) {
                    std::memcpy(nodeBuf.data() + sizeof(BtrfsHeader) + dataCursor,
                                payload.data(), payload.size());
                }
            }

            BtrfsHeader hdr{};
            std::memcpy(hdr.fsid, sb_.fsid, 16);
            hdr.bytenr = leafBytenr;
            hdr.flags = BTRFS_HEADER_FLAG_WRITTEN;
            std::memcpy(hdr.chunk_tree_uuid, sb_.dev_item.uuid, 16);
            hdr.generation = txGen;
            hdr.owner = owner;
            hdr.nritems = count;
            hdr.level = 0;

            std::memcpy(nodeBuf.data(), &hdr, sizeof(hdr));
            stampNodeChecksum(nodeBuf.data(), nodeSize);

            if (!device_->write(leafBytenr, nodeBuf.data(), nodeSize)) {
                return false;
            }

            outNodeAddrs.push_back(leafBytenr);
            BtrfsKeyPtr kp{};
            kp.key = (count > 0) ? items[span.begin].first : BtrfsDiskKey{};
            kp.blockptr = leafBytenr;
            kp.generation = txGen;
            levelPtrs.push_back(kp);
        }

        // Build interior B-tree levels (level >= 1) whenever multiple leaf nodes exist
        uint8_t currentLevel = 0;
        const size_t maxPtrsPerNode = leafDataCap / sizeof(BtrfsKeyPtr);
        if (maxPtrsPerNode < 2) return false;

        while (levelPtrs.size() > 1) {
            if (currentLevel >= BTRFS_MAX_TREE_LEVEL) return false;
            ++currentLevel;

            std::vector<BtrfsKeyPtr> nextLevelPtrs;
            size_t idx = 0;
            while (idx < levelPtrs.size()) {
                size_t count = std::min(maxPtrsPerNode, levelPtrs.size() - idx);
                uint64_t nodeBytenr = 0;
                if (!allocateSpaceLocked(nodeSize, nodeSize, txAllocRanges, nodeBytenr)) {
                    return false;
                }

                std::fill(nodeBuf.begin(), nodeBuf.end(), 0);
                for (size_t i = 0; i < count; ++i) {
                    std::memcpy(nodeBuf.data() + sizeof(BtrfsHeader) + i * sizeof(BtrfsKeyPtr),
                                &levelPtrs[idx + i], sizeof(BtrfsKeyPtr));
                }

                BtrfsHeader hdr{};
                std::memcpy(hdr.fsid, sb_.fsid, 16);
                hdr.bytenr = nodeBytenr;
                hdr.flags = BTRFS_HEADER_FLAG_WRITTEN;
                std::memcpy(hdr.chunk_tree_uuid, sb_.dev_item.uuid, 16);
                hdr.generation = txGen;
                hdr.owner = owner;
                hdr.nritems = static_cast<uint32_t>(count);
                hdr.level = currentLevel;

                std::memcpy(nodeBuf.data(), &hdr, sizeof(hdr));
                stampNodeChecksum(nodeBuf.data(), nodeSize);

                if (!device_->write(nodeBytenr, nodeBuf.data(), nodeSize)) {
                    return false;
                }

                outNodeAddrs.push_back(nodeBytenr);
                BtrfsKeyPtr parentPtr{};
                parentPtr.key = levelPtrs[idx].key;
                parentPtr.blockptr = nodeBytenr;
                parentPtr.generation = txGen;
                nextLevelPtrs.push_back(parentPtr);

                idx += count;
            }
            levelPtrs = std::move(nextLevelPtrs);
        }

        outRoot = { levelPtrs[0].blockptr, currentLevel };
        return true;
    }

    bool readBTree(const BtrfsSuperBlock& sb, const std::map<uint64_t, ChunkMapping>& chunks,
                   uint64_t bytenr, uint64_t expectedOwner, uint8_t expectedLevel,
                   std::vector<BTreeItemPair>& outItems, std::vector<uint64_t>& outNodes,
                   std::unordered_set<uint64_t>& visited) const {
        if (!device_ || expectedLevel > BTRFS_MAX_TREE_LEVEL) return false;
        const uint32_t nodeSize = sb.nodesize;
        if (!visited.insert(bytenr).second) {
            return false; // Cycle detected
        }

        std::vector<uint8_t> nodeBuf;
        bool boundsOk = false;
        bool readOk = false;
        if (!readVerifiedMetadataNode(sb, chunks, bytenr, nodeBuf, boundsOk, readOk)) {
            return false;
        }

        BtrfsHeader hdr{};
        std::memcpy(&hdr, nodeBuf.data(), sizeof(hdr));
        if (std::memcmp(hdr.fsid, expectedNodeFsid(sb), 16) != 0) return false;
        if (hdr.bytenr != bytenr) return false;
        if (!isAcceptableTreeOwner(hdr.owner, expectedOwner)) return false;
        if (hdr.level != expectedLevel) return false;

        outNodes.push_back(bytenr);
        const uint32_t leafDataCap = nodeSize - static_cast<uint32_t>(sizeof(BtrfsHeader));

        if (hdr.level == 0) {
            uint64_t tableBytes = static_cast<uint64_t>(hdr.nritems) * sizeof(BtrfsItem);
            if (tableBytes > leafDataCap) return false;

            BtrfsDiskKey prevKey{};
            for (uint32_t i = 0; i < hdr.nritems; ++i) {
                BtrfsItem diskItem{};
                std::memcpy(&diskItem, nodeBuf.data() + sizeof(BtrfsHeader) + static_cast<size_t>(i) * sizeof(BtrfsItem),
                            sizeof(diskItem));
                if (diskItem.offset < tableBytes || diskItem.offset > leafDataCap ||
                    diskItem.size > leafDataCap - diskItem.offset) {
                    return false;
                }
                if (i > 0 && !(prevKey < diskItem.key)) {
                    return false;
                }
                prevKey = diskItem.key;

                std::vector<uint8_t> payload(diskItem.size);
                if (diskItem.size > 0) {
                    std::memcpy(payload.data(), nodeBuf.data() + sizeof(BtrfsHeader) + diskItem.offset, diskItem.size);
                }
                outItems.emplace_back(diskItem.key, std::move(payload));
            }
            return true;
        }

        // Interior node (level > 0)
        if (hdr.nritems == 0) return false;
        uint64_t ptrTableBytes = static_cast<uint64_t>(hdr.nritems) * sizeof(BtrfsKeyPtr);
        if (ptrTableBytes > leafDataCap) return false;

        for (uint32_t i = 0; i < hdr.nritems; ++i) {
            BtrfsKeyPtr kp{};
            std::memcpy(&kp, nodeBuf.data() + sizeof(BtrfsHeader) + static_cast<size_t>(i) * sizeof(BtrfsKeyPtr),
                        sizeof(kp));
            const uint64_t childBlock = kp.blockptr;
            if (!readBTree(sb, chunks, childBlock, expectedOwner, static_cast<uint8_t>(hdr.level - 1),
                           outItems, outNodes, visited)) {
                return false;
            }
        }
        return true;
    }

    bool scrubBTree(const BtrfsSuperBlock& sb, const std::map<uint64_t, ChunkMapping>& chunks,
                    uint64_t bytenr, uint64_t expectedOwner, uint8_t expectedLevel,
                    std::vector<BTreeItemPair>& outItems, BtrfsScrubReport& report,
                    std::unordered_set<uint64_t>& visited) const {
        if (!device_ || expectedLevel > BTRFS_MAX_TREE_LEVEL) {
            report.checksumErrors++;
            report.errors.push_back("Invalid B-tree level for owner " + std::to_string(expectedOwner) + ".");
            return false;
        }
        const uint32_t nodeSize = sb.nodesize;
        if (!visited.insert(bytenr).second) {
            report.checksumErrors++;
            report.errors.push_back("B-tree cycle detected at " + hexAddr(bytenr) + ".");
            return false;
        }

        report.totalBlocksScanned += 1;
        report.totalBytesVerified += nodeSize;

        std::vector<uint8_t> nodeBuf;
        bool boundsOk = false;
        bool readOk = false;
        if (!readVerifiedMetadataNode(sb, chunks, bytenr, nodeBuf, boundsOk, readOk)) {
            report.checksumErrors++;
            if (!boundsOk) {
                report.errors.push_back("B-tree node pointer out of device/chunk bounds at " + hexAddr(bytenr) + ".");
            } else if (!readOk) {
                report.errors.push_back("Failed to read B-tree node at " + hexAddr(bytenr) + ".");
            } else {
                report.errors.push_back("B-tree node CRC32C bit-rot detected at " + hexAddr(bytenr) +
                                        " (owner " + std::to_string(expectedOwner) + ").");
            }
            return false;
        }

        BtrfsHeader hdr{};
        std::memcpy(&hdr, nodeBuf.data(), sizeof(hdr));
        if (std::memcmp(hdr.fsid, expectedNodeFsid(sb), 16) != 0 || hdr.bytenr != bytenr ||
            !isAcceptableTreeOwner(hdr.owner, expectedOwner) || hdr.level != expectedLevel) {
            report.checksumErrors++;
            report.errors.push_back("B-tree node header mismatch at " + hexAddr(bytenr) +
                                    " (expected owner " + std::to_string(expectedOwner) + ").");
            return false;
        }

        const uint32_t leafDataCap = nodeSize - static_cast<uint32_t>(sizeof(BtrfsHeader));
        if (hdr.level == 0) {
            uint64_t tableBytes = static_cast<uint64_t>(hdr.nritems) * sizeof(BtrfsItem);
            if (tableBytes > leafDataCap) {
                report.checksumErrors++;
                report.errors.push_back("Corrupt leaf item count at " + hexAddr(bytenr) + ".");
                return false;
            }

            BtrfsDiskKey prevKey{};
            for (uint32_t i = 0; i < hdr.nritems; ++i) {
                BtrfsItem diskItem{};
                std::memcpy(&diskItem, nodeBuf.data() + sizeof(BtrfsHeader) + static_cast<size_t>(i) * sizeof(BtrfsItem),
                            sizeof(diskItem));
                if (diskItem.offset < tableBytes || diskItem.offset > leafDataCap ||
                    diskItem.size > leafDataCap - diskItem.offset ||
                    (i > 0 && !(prevKey < diskItem.key))) {
                    report.checksumErrors++;
                    report.errors.push_back("Corrupt leaf item bounds or key order at " + hexAddr(bytenr) + ".");
                    return false;
                }
                prevKey = diskItem.key;

                std::vector<uint8_t> payload(diskItem.size);
                if (diskItem.size > 0) {
                    std::memcpy(payload.data(), nodeBuf.data() + sizeof(BtrfsHeader) + diskItem.offset, diskItem.size);
                }
                outItems.emplace_back(diskItem.key, std::move(payload));
            }
            return true;
        }

        // Interior node: continue scrubbing all children even if one sibling fails
        if (hdr.nritems == 0 || static_cast<uint64_t>(hdr.nritems) * sizeof(BtrfsKeyPtr) > leafDataCap) {
            report.checksumErrors++;
            report.errors.push_back("Corrupt interior node pointer count at " + hexAddr(bytenr) + ".");
            return false;
        }

        bool allChildrenOk = true;
        for (uint32_t i = 0; i < hdr.nritems; ++i) {
            BtrfsKeyPtr kp{};
            std::memcpy(&kp, nodeBuf.data() + sizeof(BtrfsHeader) + static_cast<size_t>(i) * sizeof(BtrfsKeyPtr),
                        sizeof(kp));
            const uint64_t childBlock = kp.blockptr;
            if (!scrubBTree(sb, chunks, childBlock, expectedOwner, static_cast<uint8_t>(hdr.level - 1),
                            outItems, report, visited)) {
                allChildrenOk = false;
            }
        }
        return allChildrenOk;
    }

    bool verifyTreeRootReachable(const BtrfsSuperBlock& sb) const {
        if (sb.root == 0) return false;
        std::map<uint64_t, ChunkMapping> chunks;
        if (sb.sys_chunk_array_size > 0 && !parseSysChunkArray(sb, chunks)) {
            return false;
        }
        if (sb.chunk_root != 0) {
            std::vector<BTreeItemPair> chunkItems;
            std::vector<uint64_t> chunkNodes;
            std::unordered_set<uint64_t> visitedChunk;
            if (!readBTree(sb, chunks, sb.chunk_root, BTRFS_CHUNK_TREE_OBJECTID,
                           sb.chunk_root_level, chunkItems, chunkNodes, visitedChunk)) {
                return false;
            }
            if (!parseChunkTreeItems(chunkItems, chunks)) {
                return false;
            }
        }
        std::vector<BTreeItemPair> rootItems;
        std::vector<uint64_t> rootNodes;
        std::unordered_set<uint64_t> visited;
        return readBTree(sb, chunks, sb.root, BTRFS_ROOT_TREE_OBJECTID, sb.root_level, rootItems, rootNodes, visited);
    }

    // ------------------------------------------------------------------------
    // Item Serialization Helpers (FS Tree, CSUM Tree, Extent Tree, Root Tree)
    // ------------------------------------------------------------------------
    static bool parseCsumTreeItems(const BtrfsSuperBlock& sb, const std::vector<BTreeItemPair>& items,
                                   std::map<uint64_t, uint32_t>& outCsums) {
        for (const auto& [key, payload] : items) {
            if (key.objectid == BTRFS_EXTENT_CSUM_OBJECTID && key.type == BTRFS_EXTENT_CSUM_KEY) {
                if ((payload.size() % sizeof(uint32_t)) != 0) return false;
                size_t count = payload.size() / sizeof(uint32_t);
                const uint64_t secSz = sb.sectorsize;
                for (size_t i = 0; i < count; ++i) {
                    if (static_cast<uint64_t>(i) > (UINT64_MAX - key.offset) / secSz) {
                        return false;
                    }
                    uint32_t crc = 0;
                    std::memcpy(&crc, payload.data() + i * sizeof(uint32_t), sizeof(uint32_t));
                    outCsums[key.offset + static_cast<uint64_t>(i) * secSz] = crc;
                }
            }
        }
        return true;
    }

    std::vector<BTreeItemPair> serializeFsTreeItems(uint64_t subvolId, uint64_t txGen) const {
        std::vector<BTreeItemPair> items;
        auto treeIt = trees_.find(subvolId);
        if (treeIt == trees_.end()) return items;

        for (const auto& [ino, rec] : treeIt->second) {
            // 1. BTRFS_INODE_ITEM_KEY
            {
                BtrfsDiskKey k{ ino, BTRFS_INODE_ITEM_KEY, 0 };
                std::vector<uint8_t> payload(sizeof(BtrfsInodeItem));
                std::memcpy(payload.data(), &rec.item, sizeof(BtrfsInodeItem));
                items.emplace_back(k, std::move(payload));
            }

            // 2. BTRFS_EXTENT_DATA_KEY (inline or regular disk-backed extents)
            if ((rec.item.mode & 0040000) == 0) {
                if (!rec.extents.empty()) {
                    for (const auto& [fileOff, ext] : rec.extents) {
                        BtrfsDiskKey k{ ino, BTRFS_EXTENT_DATA_KEY, fileOff };
                        std::vector<uint8_t> payload(sizeof(BtrfsFileExtentItem));
                        std::memcpy(payload.data(), &ext, sizeof(BtrfsFileExtentItem));
                        items.emplace_back(k, std::move(payload));
                    }
                } else if (!rec.inlineData.empty()) {
                    BtrfsDiskKey k{ ino, BTRFS_EXTENT_DATA_KEY, 0 };
                    BtrfsFileExtentItem hdr{};
                    hdr.generation = rec.item.transid ? rec.item.transid : txGen;
                    hdr.ram_bytes = rec.inlineData.size();
                    hdr.compression = 0;
                    hdr.encryption = 0;
                    hdr.other_encoding = 0;
                    hdr.type = BTRFS_FILE_EXTENT_INLINE;

                    std::vector<uint8_t> payload(BTRFS_FILE_EXTENT_INLINE_DATA_START + rec.inlineData.size());
                    std::memcpy(payload.data(), &hdr, BTRFS_FILE_EXTENT_INLINE_DATA_START);
                    std::memcpy(payload.data() + BTRFS_FILE_EXTENT_INLINE_DATA_START,
                                rec.inlineData.data(), rec.inlineData.size());
                    items.emplace_back(k, std::move(payload));
                }
            }
        }

        // 3. BTRFS_DIR_ITEM_KEY (hash-bucketed) & BTRFS_DIR_INDEX_KEY (sequentially indexed)
        auto dirSubIt = dirEntries_.find(subvolId);
        if (dirSubIt != dirEntries_.end()) {
            for (const auto& [parentIno, entries] : dirSubIt->second) {
                std::map<uint64_t, std::vector<uint8_t>> dirHashBuckets;
                for (size_t i = 0; i < entries.size(); ++i) {
                    const auto& e = entries[i];
                    BtrfsDirItem di{};
                    di.location = { e.inodeNumber, BTRFS_INODE_ITEM_KEY, 0 };
                    di.transid = txGen;
                    di.data_len = 0;
                    di.name_len = static_cast<uint16_t>(e.name.size());
                    di.type = e.fileType;

                    std::vector<uint8_t> dirPayload(sizeof(BtrfsDirItem) + e.name.size());
                    std::memcpy(dirPayload.data(), &di, sizeof(BtrfsDirItem));
                    if (!e.name.empty()) {
                        std::memcpy(dirPayload.data() + sizeof(BtrfsDirItem), e.name.data(), e.name.size());
                    }

                    // Hash bucket for BTRFS_DIR_ITEM_KEY
                    uint64_t nameHash = static_cast<uint64_t>(Crc32c::Calculate(e.name.data(), e.name.size()));
                    auto& bucket = dirHashBuckets[nameHash];
                    bucket.insert(bucket.end(), dirPayload.begin(), dirPayload.end());

                    // Canonical ordered index for BTRFS_DIR_INDEX_KEY (starting at index 2)
                    BtrfsDiskKey idxKey{ parentIno, BTRFS_DIR_INDEX_KEY, 2ULL + static_cast<uint64_t>(i) };
                    items.emplace_back(idxKey, std::move(dirPayload));
                }

                for (auto& [nameHash, bucketPayload] : dirHashBuckets) {
                    BtrfsDiskKey dirKey{ parentIno, BTRFS_DIR_ITEM_KEY, nameHash };
                    items.emplace_back(dirKey, std::move(bucketPayload));
                }
            }
        }

        return items;
    }

    std::vector<BTreeItemPair> serializeCsumTreeItems() const {
        std::vector<BTreeItemPair> items;
        if (csumMap_.empty()) return items;

        // Pack contiguous sector checksums into chunks that fit comfortably inside a single leaf
        const uint32_t leafCap = sb_.nodesize - static_cast<uint32_t>(sizeof(BtrfsHeader)) - static_cast<uint32_t>(sizeof(BtrfsItem));
        const size_t maxCsumsPerItem = std::max<size_t>(1, std::min<size_t>(1024, leafCap / (2 * sizeof(uint32_t))));

        auto it = csumMap_.begin();
        while (it != csumMap_.end()) {
            uint64_t runStart = it->first;
            uint64_t expectedNext = runStart;
            std::vector<uint32_t> chunk;
            chunk.reserve(std::min<size_t>(maxCsumsPerItem, 64));

            while (it != csumMap_.end() && it->first == expectedNext && chunk.size() < maxCsumsPerItem) {
                chunk.push_back(it->second);
                expectedNext += sb_.sectorsize;
                ++it;
            }

            BtrfsDiskKey k{ BTRFS_EXTENT_CSUM_OBJECTID, BTRFS_EXTENT_CSUM_KEY, runStart };
            std::vector<uint8_t> payload(chunk.size() * sizeof(uint32_t));
            std::memcpy(payload.data(), chunk.data(), payload.size());
            items.emplace_back(k, std::move(payload));
        }

        return items;
    }

    std::map<std::pair<uint64_t, uint64_t>, uint64_t> collectLiveDataExtents() const {
        // (disk_bytenr, disk_num_bytes) -> reference count across all subvolumes & snapshots
        std::map<std::pair<uint64_t, uint64_t>, uint64_t> refs;
        for (const auto& [subId, tree] : trees_) {
            (void)subId;
            for (const auto& [ino, rec] : tree) {
                (void)ino;
                for (const auto& [fileOff, ext] : rec.extents) {
                    (void)fileOff;
                    const uint64_t dByte = ext.disk_bytenr;
                    const uint64_t dLen = ext.disk_num_bytes;
                    if (ext.type == BTRFS_FILE_EXTENT_REG && dByte != 0 && dLen > 0) {
                        refs[{ dByte, dLen }] += 1;
                    }
                }
            }
        }
        return refs;
    }

    void garbageCollectCsums(const std::map<std::pair<uint64_t, uint64_t>, uint64_t>& liveDataExtents) {
        if (liveDataExtents.empty()) {
            csumMap_.clear();
            return;
        }
        std::map<uint64_t, uint32_t> filtered;
        for (const auto& [extSpan, refCount] : liveDataExtents) {
            (void)refCount;
            uint64_t start = extSpan.first;
            uint64_t len = extSpan.second;
            for (uint64_t rel = 0; rel < len; rel += sb_.sectorsize) {
                uint64_t addr = start + rel;
                auto it = csumMap_.find(addr);
                if (it != csumMap_.end()) {
                    filtered[addr] = it->second;
                }
            }
        }
        csumMap_ = std::move(filtered);
    }

    // ------------------------------------------------------------------------
    // Atomic Copy-on-Write Transaction Commit
    // ------------------------------------------------------------------------
    bool commitTransactionLocked(const std::set<uint64_t>& dirtySubvols,
                                 bool writeChunkTree,
                                 bool writeCsumTree,
                                 std::vector<DiskRange>& txAllocRanges) {
        if (!device_) return false;
        const uint64_t txGen = sb_.generation + 1;

        // Snapshot rollback metadata
        uint64_t savedAllocCursor = allocCursor_;
        auto savedSubvolRoots = subvolRoots_;
        auto savedSubvolNodes = subvolTreeNodes_;
        auto savedChunkNodes = chunkTreeNodes_;
        auto savedCsumRoot = csumTreeRoot_;
        auto savedCsumNodes = csumTreeNodes_;
        auto savedExtentRoot = extentTreeRoot_;
        auto savedExtentNodes = extentTreeNodes_;
        auto savedRootNodes = rootTreeNodes_;
        auto savedCsumMap = csumMap_;
        BtrfsSuperBlock savedSb = sb_;

        auto rollback = [&]() {
            allocCursor_ = savedAllocCursor;
            subvolRoots_ = std::move(savedSubvolRoots);
            subvolTreeNodes_ = std::move(savedSubvolNodes);
            chunkTreeNodes_ = std::move(savedChunkNodes);
            csumTreeRoot_ = savedCsumRoot;
            csumTreeNodes_ = std::move(savedCsumNodes);
            extentTreeRoot_ = savedExtentRoot;
            extentTreeNodes_ = std::move(savedExtentNodes);
            rootTreeNodes_ = std::move(savedRootNodes);
            csumMap_ = std::move(savedCsumMap);
            sb_ = savedSb;
        };

        // 1. Write Chunk Tree (on initial format)
        if (writeChunkTree || sb_.chunk_root == 0) {
            std::vector<BTreeItemPair> chunkItems;
            BtrfsDiskKey devKey{ BTRFS_DEV_TREE_OBJECTID, BTRFS_DEV_ITEM_KEY, sb_.dev_item.devid };
            std::vector<uint8_t> devPayload(sizeof(BtrfsDevItem));
            std::memcpy(devPayload.data(), &sb_.dev_item, sizeof(BtrfsDevItem));
            chunkItems.emplace_back(devKey, std::move(devPayload));

            TreeRootLoc chunkLoc{};
            std::vector<uint64_t> newChunkNodes;
            if (!writeBTreeLocked(chunkItems, BTRFS_CHUNK_TREE_OBJECTID, txGen, txAllocRanges, chunkLoc, newChunkNodes)) {
                rollback();
                return false;
            }
            sb_.chunk_root = chunkLoc.bytenr;
            sb_.chunk_root_level = chunkLoc.level;
            sb_.chunk_root_generation = txGen;
            chunkTreeNodes_ = std::move(newChunkNodes);
        }

        // 2. CoW-write all dirty Subvolume / Snapshot FS Trees
        for (uint64_t subId : dirtySubvols) {
            if (subvolumes_.find(subId) == subvolumes_.end()) continue;
            auto fsItems = serializeFsTreeItems(subId, txGen);
            TreeRootLoc subLoc{};
            std::vector<uint64_t> newSubNodes;
            if (!writeBTreeLocked(fsItems, subId, txGen, txAllocRanges, subLoc, newSubNodes)) {
                rollback();
                return false;
            }
            subvolRoots_[subId] = subLoc;
            subvolTreeNodes_[subId] = std::move(newSubNodes);
            subvolumes_[subId].generation = txGen;
        }

        // 3. Collect all live data extents and garbage-collect unreferenced sector checksums
        auto liveDataExtents = collectLiveDataExtents();
        if (writeCsumTree || csumTreeRoot_.bytenr == 0) {
            garbageCollectCsums(liveDataExtents);
            auto csumItems = serializeCsumTreeItems();
            TreeRootLoc newCsumLoc{};
            std::vector<uint64_t> newCsumNodes;
            if (!writeBTreeLocked(csumItems, BTRFS_CSUM_TREE_OBJECTID, txGen, txAllocRanges, newCsumLoc, newCsumNodes)) {
                rollback();
                return false;
            }
            csumTreeRoot_ = newCsumLoc;
            csumTreeNodes_ = std::move(newCsumNodes);
        }

        // Compute per-subvolume bytes_used and live physical data bytes
        uint64_t uniqueDataBytes = 0;
        for (const auto& [span, refs] : liveDataExtents) {
            (void)refs;
            uniqueDataBytes += span.second;
        }
        for (auto& [subId, subInfo] : subvolumes_) {
            uint64_t subMetaBytes = static_cast<uint64_t>(subvolTreeNodes_[subId].size()) * sb_.nodesize;
            uint64_t subDataBytes = 0;
            auto tIt = trees_.find(subId);
            if (tIt != trees_.end()) {
                for (const auto& [ino, rec] : tIt->second) {
                    (void)ino;
                    subDataBytes += computeInodeNBytes(rec);
                }
            }
            subInfo.bytes_used = subMetaBytes + subDataBytes;
        }

        // 4. CoW-write Extent / Free-Space Allocator Tree (owner = 2)
        {
            std::vector<BTreeItemPair> extentItems;

            uint64_t metaNodeCount = chunkTreeNodes_.size() + csumTreeNodes_.size();
            for (const auto& [subId, nodes] : subvolTreeNodes_) {
                (void)subId;
                metaNodeCount += nodes.size();
            }

            BtrfsAllocCursorItem cursorItem{};
            cursorItem.next_alloc_offset = allocCursor_;
            cursorItem.next_free_inode = nextFreeInode_;
            cursorItem.next_free_subvol_id = nextFreeSubvolId_;
            cursorItem.live_metadata_bytes = (metaNodeCount + 2ULL) * sb_.nodesize;
            cursorItem.live_data_bytes = uniqueDataBytes;

            BtrfsDiskKey cursorKey{ 0, BTRFS_FREE_SPACE_INFO_KEY, 0 };
            std::vector<uint8_t> cursorPayload(sizeof(cursorItem));
            std::memcpy(cursorPayload.data(), &cursorItem, sizeof(cursorItem));
            extentItems.emplace_back(cursorKey, std::move(cursorPayload));

            for (const auto& [span, refs] : liveDataExtents) {
                BtrfsDiskKey extKey{ span.first, BTRFS_EXTENT_ITEM_KEY, span.second };
                BtrfsExtentItem ei{};
                ei.refs = refs;
                ei.generation = txGen;
                ei.flags = BTRFS_EXTENT_FLAG_DATA;
                std::vector<uint8_t> payload(sizeof(ei));
                std::memcpy(payload.data(), &ei, sizeof(ei));
                extentItems.emplace_back(extKey, std::move(payload));
            }

            TreeRootLoc newExtentLoc{};
            std::vector<uint64_t> newExtentNodes;
            if (!writeBTreeLocked(extentItems, BTRFS_EXTENT_TREE_OBJECTID, txGen, txAllocRanges, newExtentLoc, newExtentNodes)) {
                rollback();
                return false;
            }
            extentTreeRoot_ = newExtentLoc;
            extentTreeNodes_ = std::move(newExtentNodes);
        }

        // 5. CoW-write Root Tree (owner = 1) referencing Extent Tree, CSUM Tree, and all Subvolumes/Snapshots
        TreeRootLoc newRootLoc{};
        std::vector<uint64_t> newRootNodes;
        {
            std::vector<BTreeItemPair> rootItems;

            auto emitRootItem = [&](uint64_t objId, TreeRootLoc loc, uint64_t gen,
                                    uint64_t bytesUsed, bool isSnap) {
                BtrfsRootItem ri{};
                ri.generation = gen;
                ri.root_dirid = BTRFS_FIRST_FREE_OBJECTID;
                ri.bytenr = loc.bytenr;
                ri.bytes_used = bytesUsed;
                ri.level = loc.level;
                ri.generation_v2 = gen;
                ri.refs = 1;
                ri.ctransid = gen;
                ri.otransid = gen;
                if (isSnap) {
                    ri.flags |= BTRFS_ROOT_FLAG_SNAPSHOT;
                    ri.stransid = gen;
                }
                BtrfsDiskKey k{ objId, BTRFS_ROOT_ITEM_KEY, 0 };
                std::vector<uint8_t> payload(sizeof(ri));
                std::memcpy(payload.data(), &ri, sizeof(ri));
                rootItems.emplace_back(k, std::move(payload));
            };

            emitRootItem(BTRFS_EXTENT_TREE_OBJECTID, extentTreeRoot_, txGen,
                         static_cast<uint64_t>(extentTreeNodes_.size()) * sb_.nodesize, false);
            emitRootItem(BTRFS_CSUM_TREE_OBJECTID, csumTreeRoot_, txGen,
                         static_cast<uint64_t>(csumTreeNodes_.size()) * sb_.nodesize, false);

            for (const auto& [subId, subInfo] : subvolumes_) {
                auto locIt = subvolRoots_.find(subId);
                if (locIt == subvolRoots_.end()) {
                    rollback();
                    return false;
                }
                emitRootItem(subId, locIt->second, subInfo.generation, subInfo.bytes_used, subInfo.is_snapshot);

                // Emit BTRFS_ROOT_BACKREF_KEY with BtrfsRootRef + subvolume name
                BtrfsRootRef ref{};
                ref.dirid = BTRFS_FIRST_FREE_OBJECTID;
                ref.sequence = 0;
                ref.name_len = static_cast<uint16_t>(subInfo.name.size());

                BtrfsDiskKey backKey{ subId, BTRFS_ROOT_BACKREF_KEY, subInfo.parent_id };
                std::vector<uint8_t> refPayload(sizeof(BtrfsRootRef) + subInfo.name.size());
                std::memcpy(refPayload.data(), &ref, sizeof(BtrfsRootRef));
                if (!subInfo.name.empty()) {
                    std::memcpy(refPayload.data() + sizeof(BtrfsRootRef), subInfo.name.data(), subInfo.name.size());
                }
                rootItems.emplace_back(backKey, std::move(refPayload));
            }

            if (!writeBTreeLocked(rootItems, BTRFS_ROOT_TREE_OBJECTID, txGen, txAllocRanges, newRootLoc, newRootNodes)) {
                rollback();
                return false;
            }
            rootTreeNodes_ = std::move(newRootNodes);
        }

        // 6. Compute exact total live physical bytes & build next-generation committed live ranges
        std::vector<DiskRange> nextLiveRanges;
        uint64_t totalLiveMetaNodes = chunkTreeNodes_.size() + rootTreeNodes_.size() +
                                      extentTreeNodes_.size() + csumTreeNodes_.size();
        auto appendNodes = [&](const std::vector<uint64_t>& nodes) {
            for (uint64_t addr : nodes) {
                nextLiveRanges.push_back({ addr, addr + sb_.nodesize });
            }
        };
        appendNodes(chunkTreeNodes_);
        appendNodes(rootTreeNodes_);
        appendNodes(extentTreeNodes_);
        appendNodes(csumTreeNodes_);
        for (const auto& [subId, nodes] : subvolTreeNodes_) {
            (void)subId;
            totalLiveMetaNodes += nodes.size();
            appendNodes(nodes);
        }
        for (const auto& [span, refs] : liveDataExtents) {
            (void)refs;
            nextLiveRanges.push_back({ span.first, span.first + span.second });
        }

        sb_.generation = txGen;
        sb_.root = newRootLoc.bytenr;
        sb_.root_level = newRootLoc.level;
        sb_.bytes_used = totalLiveMetaNodes * sb_.nodesize + uniqueDataBytes;
        sb_.dev_item.bytes_used = sb_.bytes_used;
        sb_.dev_item.generation = txGen;

        // 7. CoW Crash-Consistency Barrier: flush all new data & tree blocks BEFORE flipping superblocks
        if (!device_->flush()) {
            rollback();
            return false;
        }
        if (!writeSuperblockAndBackups()) {
            rollback();
            return false;
        }
        if (!device_->flush()) {
            rollback();
            return false;
        }

        // 8. Reclaim old generation blocks by atomically switching committedLiveRanges_
        committedLiveRanges_ = mergeRanges(std::move(nextLiveRanges));
        return true;
    }

    bool writeSuperblockAndBackups() {
        if (!device_) return false;
        sb_.bytenr = BTRFS_SUPER_INFO_OFFSET;
        stampSuperblockChecksum(sb_);

        if (!device_->write(BTRFS_SUPER_INFO_OFFSET, &sb_, sizeof(sb_))) {
            return false;
        }

        // Write verified backup mirror (0x4000000 on >= 65 MiB volumes, else 0x20000 on small volumes)
        const uint64_t sbTotal = sb_.total_bytes;
        const uint64_t effectiveSize = std::min<uint64_t>(sbTotal, device_->size());
        const uint64_t backupOff = selectBackupSuperblockOffset(effectiveSize);
        if (backupOff != 0) {
            BtrfsSuperBlock backup = sb_;
            backup.bytenr = backupOff;
            stampSuperblockChecksum(backup);
            if (!device_->write(backupOff, &backup, sizeof(backup))) {
                return false;
            }
        }
        return true;
    }

    static void splitPath(const std::string& path, std::string& parentPath, std::string& name) {
        if (path.empty() || path == "/") {
            parentPath = "/";
            name = "";
            return;
        }

        std::string clean = path;
        while (clean.size() > 1 && clean.back() == '/') {
            clean.pop_back();
        }

        size_t lastSlash = clean.find_last_of('/');
        if (lastSlash == std::string::npos) {
            parentPath = "/";
            name = clean;
        } else if (lastSlash == 0) {
            parentPath = "/";
            name = clean.substr(1);
        } else {
            parentPath = clean.substr(0, lastSlash);
            name = clean.substr(lastSlash + 1);
        }
    }

    uint64_t resolvePath(const std::string& path, uint64_t subvolId) const {
        if (trees_.find(subvolId) == trees_.end()) {
            return 0;
        }
        if (path.empty() || path == "/") {
            return BTRFS_FIRST_FREE_OBJECTID; // Root directory inode
        }

        std::stringstream ss(path);
        std::string segment;
        uint64_t currentInode = BTRFS_FIRST_FREE_OBJECTID;

        while (std::getline(ss, segment, '/')) {
            if (segment.empty() || segment == ".") continue;
            if (segment == "..") {
                auto subIt = trees_.find(subvolId);
                if (subIt != trees_.end()) {
                    auto it = subIt->second.find(currentInode);
                    if (it != subIt->second.end()) {
                        currentInode = it->second.parentInode;
                        continue;
                    }
                }
            }

            uint64_t child = findChildInode(currentInode, segment, subvolId);
            if (child == 0) return 0;
            currentInode = child;
        }
        return currentInode;
    }

    uint64_t findChildInode(uint64_t parentInode, const std::string& name, uint64_t subvolId) const {
        auto subIt = dirEntries_.find(subvolId);
        if (subIt == dirEntries_.end()) return 0;

        auto dirIt = subIt->second.find(parentInode);
        if (dirIt == subIt->second.end()) return 0;

        for (const auto& entry : dirIt->second) {
            if (entry.name == name) {
                return entry.inodeNumber;
            }
        }
        return 0;
    }
};

} // namespace titanbtrfs
