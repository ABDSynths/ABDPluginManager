#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace abd::pm
{

struct EmbeddedResource
{
    const char* path = nullptr;
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
    const char* mimeType = nullptr;
};

std::span<const EmbeddedResource> getEmbeddedUiResources();

} // namespace abd::pm
