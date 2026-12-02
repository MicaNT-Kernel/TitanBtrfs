#pragma once

#include <vector>
#include <span>
#include <cstdint>
#include <cstring>
#include <array>
#include <algorithm>

namespace titanbtrfs {

// ============================================================================
// ISO C++23 LZ4 & RLE Fast Compression Engine
// Clean-room, zero external dependencies
// ============================================================================

class CompressionEngine {
public:
    // ------------------------------------------------------------------------
    // Run-Length Encoding (Zero / Uniform Block Detection)
    // ------------------------------------------------------------------------
    static bool IsAllZero(std::span<const uint8_t> src) noexcept {
        const size_t u64Count = src.size() / sizeof(uint64_t);
        for (size_t i = 0; i < u64Count; ++i) {
            uint64_t word = 0;
            std::memcpy(&word, src.data() + (i * sizeof(uint64_t)), sizeof(uint64_t));
            if (word != 0) return false;
        }
        for (size_t i = u64Count * sizeof(uint64_t); i < src.size(); ++i) {
            if (src[i] != 0) return false;
        }
        return true;
    }

    static size_t CompressRLE(std::span<const uint8_t> src, std::vector<uint8_t>& dst) {
        dst.clear();
        if (src.empty()) return 0;

        if (IsAllZero(src)) {
            dst.push_back(0xFF);
            const uint64_t sz = src.size();
            for (size_t i = 0; i < 8; ++i) {
                dst.push_back(static_cast<uint8_t>((sz >> (i * 8)) & 0xFF));
            }
            return dst.size();
        }

        size_t i = 0;
        while (i < src.size()) {
            uint8_t val = src[i];
            size_t run = 1;
            while (i + run < src.size() && src[i + run] == val && run < 255) {
                ++run;
            }
            dst.push_back(static_cast<uint8_t>(run));
            dst.push_back(val);
            i += run;
        }
        return dst.size();
    }

    static bool DecompressRLE(std::span<const uint8_t> src, std::span<uint8_t> dst) noexcept {
        if (src.empty()) return dst.empty();
        if (dst.empty()) return false;
        if (src[0] == 0xFF && src.size() == 9) {
            uint64_t encodedLen = 0;
            for (size_t i = 0; i < 8; ++i) {
                encodedLen |= static_cast<uint64_t>(src[1 + i]) << (i * 8);
            }
            if (encodedLen != dst.size()) return false;
            std::memset(dst.data(), 0, dst.size());
            return true;
        }

        size_t srcIdx = 0;
        size_t dstIdx = 0;
        while (srcIdx + 1 < src.size() && dstIdx < dst.size()) {
            uint8_t run = src[srcIdx++];
            uint8_t val = src[srcIdx++];
            if (run == 0) return false;
            size_t toWrite = std::min(static_cast<size_t>(run), dst.size() - dstIdx);
            std::memset(dst.data() + dstIdx, val, toWrite);
            dstIdx += toWrite;
        }
        return dstIdx == dst.size() && srcIdx == src.size();
    }

    // ------------------------------------------------------------------------
    // Standard LZ4 Block Compression
    // ------------------------------------------------------------------------
    static size_t CompressLZ4(std::span<const uint8_t> src, std::vector<uint8_t>& dst) {
        dst.clear();
        const size_t srcSize = src.size();
        if (srcSize == 0) return 0;

        dst.reserve(srcSize + (srcSize / 255) + 16);

        constexpr size_t HASH_BITS = 12;
        constexpr size_t HASH_SIZE = 1 << HASH_BITS;
        std::array<int32_t, HASH_SIZE> hashTable{};
        hashTable.fill(-1);

        auto hash4 = [](const uint8_t* p) noexcept -> uint32_t {
            uint32_t v;
            std::memcpy(&v, p, sizeof(v));
            return (v * 2654435761U) >> (32 - HASH_BITS);
        };

        const uint8_t* const srcBase = src.data();
        const uint8_t* ip = srcBase;
        const uint8_t* const ipEnd = srcBase + srcSize;
        const uint8_t* const mflimit = (srcSize > 12) ? (ipEnd - 12) : srcBase;
        const uint8_t* anchor = ip;

        while (ip < mflimit) {
            uint32_t h = hash4(ip);
            int32_t matchPos = hashTable[h];
            if (ip - srcBase <= INT32_MAX) {
                hashTable[h] = static_cast<int32_t>(ip - srcBase);
            }

            if (matchPos >= 0 && (ip - (srcBase + matchPos)) > 0 &&
                (ip - (srcBase + matchPos)) <= 65535 &&
                std::memcmp(ip, srcBase + matchPos, 4) == 0) {

                const uint8_t* match = srcBase + matchPos;
                size_t litLen = static_cast<size_t>(ip - anchor);
                size_t matchLen = 4;
                while (ip + matchLen < ipEnd && ip[matchLen] == match[matchLen]) {
                    ++matchLen;
                }

                uint16_t offset = static_cast<uint16_t>(ip - match);

                uint8_t token = static_cast<uint8_t>((std::min(litLen, size_t(15)) << 4) |
                                                     (std::min(matchLen - 4, size_t(15))));
                dst.push_back(token);

                if (litLen >= 15) {
                    size_t rem = litLen - 15;
                    while (rem >= 255) {
                        dst.push_back(255);
                        rem -= 255;
                    }
                    dst.push_back(static_cast<uint8_t>(rem));
                }

                dst.insert(dst.end(), anchor, anchor + litLen);

                dst.push_back(static_cast<uint8_t>(offset & 0xFF));
                dst.push_back(static_cast<uint8_t>((offset >> 8) & 0xFF));

                if (matchLen - 4 >= 15) {
                    size_t rem = (matchLen - 4) - 15;
                    while (rem >= 255) {
                        dst.push_back(255);
                        rem -= 255;
                    }
                    dst.push_back(static_cast<uint8_t>(rem));
                }

                ip += matchLen;
                anchor = ip;
            } else {
                ip += 1;
            }
        }

        // Trailing literals
        size_t litLen = static_cast<size_t>(ipEnd - anchor);
        if (litLen > 0) {
            uint8_t token = static_cast<uint8_t>(std::min(litLen, size_t(15)) << 4);
            dst.push_back(token);
            if (litLen >= 15) {
                size_t rem = litLen - 15;
                while (rem >= 255) {
                    dst.push_back(255);
                    rem -= 255;
                }
                dst.push_back(static_cast<uint8_t>(rem));
            }
            dst.insert(dst.end(), anchor, anchor + litLen);
        }

        return dst.size();
    }

    static bool DecompressLZ4(std::span<const uint8_t> src, std::span<uint8_t> dst) noexcept {
        if (src.empty()) return dst.empty();

        const uint8_t* ip = src.data();
        const uint8_t* const ipEnd = ip + src.size();
        uint8_t* op = dst.data();
        uint8_t* const opEnd = op + dst.size();

        while (ip < ipEnd) {
            uint8_t token = *ip++;
            size_t litLen = (token >> 4) & 0x0F;
            if (litLen == 15) {
                while (true) {
                    if (ip >= ipEnd) return false;
                    uint8_t s = *ip++;
                    if (litLen > SIZE_MAX - s) return false;
                    litLen += s;
                    if (s != 255) break;
                }
            }

            if (litLen > static_cast<size_t>(opEnd - op) || litLen > static_cast<size_t>(ipEnd - ip)) {
                return false;
            }
            if (litLen > 0) {
                std::memcpy(op, ip, litLen);
                op += litLen;
                ip += litLen;
            }

            if (ip >= ipEnd) break;

            if (static_cast<size_t>(ipEnd - ip) < 2) return false;
            uint16_t offset = static_cast<uint16_t>(ip[0] | (static_cast<uint16_t>(ip[1]) << 8));
            ip += 2;
            if (offset == 0 || static_cast<size_t>(offset) > static_cast<size_t>(op - dst.data())) {
                return false;
            }

            size_t matchLen = (token & 0x0F);
            if (matchLen == 15) {
                while (true) {
                    if (ip >= ipEnd) return false;
                    uint8_t s = *ip++;
                    if (matchLen > SIZE_MAX - s) return false;
                    matchLen += s;
                    if (s != 255) break;
                }
            }
            if (matchLen > SIZE_MAX - 4) return false;
            matchLen += 4;

            if (matchLen > static_cast<size_t>(opEnd - op)) return false;
            const uint8_t* match = op - offset;

            for (size_t i = 0; i < matchLen; ++i) {
                op[i] = match[i];
            }
            op += matchLen;
        }

        return op == opEnd;
    }
};

} // namespace titanbtrfs
