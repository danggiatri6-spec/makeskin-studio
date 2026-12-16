#pragma once

#include <cctype>
#include <exception>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

#ifdef _WIN32
#include <cwchar>
#endif

namespace makeskin {
namespace detail {

inline bool samePathComponent(const std::filesystem::path& left,
                              const std::filesystem::path& right)
{
#ifdef _WIN32
    return _wcsicmp(left.native().c_str(), right.native().c_str()) == 0;
#else
    return left == right;
#endif
}

inline bool isWithinDirectory(const std::filesystem::path& directory,
                              const std::filesystem::path& candidate)
{
    auto rootIt = directory.begin();
    auto pathIt = candidate.begin();
    for (; rootIt != directory.end(); ++rootIt, ++pathIt) {
        if (pathIt == candidate.end() || !samePathComponent(*rootIt, *pathIt))
            return false;
    }
    return true;
}

// Resolve an asset reference relative to its descriptor while preventing
// absolute paths, parent traversal, UNC/network paths and symlink escapes.
// Input strings are UTF-8; u8path preserves non-ASCII Windows paths in C++17.
inline std::string resolveContainedAssetPath(const std::string& descriptorFile,
                                             const std::string& reference,
                                             const std::string& defaultExtension = {})
{
    if (descriptorFile.empty() || reference.empty())
        return {};

    try {
        const std::filesystem::path ref = std::filesystem::u8path(reference);
        if (ref.empty() || ref.is_absolute() || ref.has_root_name() ||
            ref.has_root_directory())
            return {};

        const std::string normalizedReference = ref.generic_u8string();
        if (normalizedReference.rfind("//", 0) == 0 ||
            normalizedReference.rfind("\\\\", 0) == 0 ||
            (normalizedReference.size() >= 2 &&
             std::isalpha(static_cast<unsigned char>(normalizedReference[0])) &&
             normalizedReference[1] == ':'))
            return {};

        for (const auto& component : ref) {
            if (component == std::filesystem::path(".."))
                return {};
        }

        const auto descriptor = std::filesystem::absolute(
            std::filesystem::u8path(descriptorFile)).lexically_normal();
        const auto root = std::filesystem::weakly_canonical(descriptor.parent_path());
        auto candidate = (descriptor.parent_path() / ref).lexically_normal();
        bool appendedExtension = false;

        // Do not probe the filesystem until lexical containment is established.
        const auto lexicalRoot = std::filesystem::weakly_canonical(descriptor.parent_path());
        const auto lexicalCandidate = std::filesystem::weakly_canonical(candidate);
        if (!isWithinDirectory(lexicalRoot, lexicalCandidate))
            return {};

        if (!defaultExtension.empty() && candidate.extension().empty() &&
            !std::filesystem::exists(candidate)) {
            auto withExtension = candidate;
            withExtension += defaultExtension;
            const auto canonicalWithExtension = std::filesystem::weakly_canonical(withExtension);
            if (isWithinDirectory(root, canonicalWithExtension)) {
                candidate = std::move(withExtension);
                appendedExtension = true;
            }
        }

        const auto canonicalCandidate = std::filesystem::weakly_canonical(candidate);
        if (!isWithinDirectory(root, canonicalCandidate))
            return {};

        const auto originalDescriptor = std::filesystem::u8path(descriptorFile);
        auto result = (originalDescriptor.parent_path() / ref).lexically_normal();
        if (appendedExtension)
            result += defaultExtension;
        return result.generic_u8string();
    } catch (const std::filesystem::filesystem_error&) {
        return {};
    } catch (const std::exception&) {
        return {};
    }
}

} // namespace detail
} // namespace makeskin
