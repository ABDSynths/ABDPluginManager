#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

namespace abd::pm
{

class Sha256Hasher
{
public:
    void update(const std::uint8_t* data, std::size_t len) noexcept
    {
        for (std::size_t i = 0; i < len; ++i)
        {
            block_[blockLen_++] = data[i];
            if (blockLen_ == 64)
            {
                transform(block_.data());
                bitLen_ += 512;
                blockLen_ = 0;
            }
        }
    }

    std::string finalHex()
    {
        std::size_t i = blockLen_;
        if (blockLen_ < 56)
        {
            block_[i++] = 0x80;
            while (i < 56) block_[i++] = 0x00;
        }
        else
        {
            block_[i++] = 0x80;
            while (i < 64) block_[i++] = 0x00;
            transform(block_.data());
            block_.fill(0);
        }

        bitLen_ += static_cast<std::uint64_t>(blockLen_) * 8ULL;
        for (int j = 0; j < 8; ++j)
            block_[63 - j] = static_cast<std::uint8_t>((bitLen_ >> (j * 8)) & 0xffU);
        transform(block_.data());

        std::ostringstream oss;
        oss << std::hex << std::setfill('0');
        for (std::uint32_t word : state_)
            oss << std::setw(8) << word;
        return oss.str();
    }

private:
    static constexpr std::uint32_t rotr(std::uint32_t x, std::uint32_t n) noexcept
    {
        return (x >> n) | (x << (32U - n));
    }

    void transform(const std::uint8_t* blk) noexcept
    {
        static constexpr std::array<std::uint32_t, 64> K = {
            0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
            0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
            0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
            0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
            0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
            0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
            0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
            0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
        };
        std::array<std::uint32_t, 64> w {};
        for (int i = 0; i < 16; ++i)
        {
            w[i] = (static_cast<std::uint32_t>(blk[i * 4]) << 24)
                 | (static_cast<std::uint32_t>(blk[i * 4 + 1]) << 16)
                 | (static_cast<std::uint32_t>(blk[i * 4 + 2]) << 8)
                 | static_cast<std::uint32_t>(blk[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i)
        {
            const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        auto [a, b, c, d, e, f, g, h] = state_;
        for (int i = 0; i < 64; ++i)
        {
            const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ ((~e) & g);
            const std::uint32_t temp1 = h + S1 + ch + K[i] + w[i];
            const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = S0 + maj;
            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }
        state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
        state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
    }

    std::array<std::uint8_t, 64> block_ {};
    std::size_t blockLen_ = 0;
    std::uint64_t bitLen_ = 0;
    std::array<std::uint32_t, 8> state_ = {
        0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
    };
};

inline std::string sha256Hex(const std::string& input)
{
    Sha256Hasher hasher;
    hasher.update(reinterpret_cast<const std::uint8_t*>(input.data()), input.size());
    return hasher.finalHex();
}

inline std::string sha256FileHex(const std::filesystem::path& filePath)
{
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs) return {};
    Sha256Hasher hasher;
    std::array<std::uint8_t, 65536> buf {};
    while (ifs)
    {
        ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
        const auto n = static_cast<std::size_t>(ifs.gcount());
        if (n > 0) hasher.update(buf.data(), n);
    }
    return hasher.finalHex();
}

} // namespace abd::pm
