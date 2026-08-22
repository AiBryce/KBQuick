#pragma once
#include <filesystem>
#include <string>

class DocumentInitializer
{
public:
    static constexpr const char *kBundleExtension = ".kbqnote";

    static std::filesystem::path CreateNoteBundle(
        const std::filesystem::path &parent_dir,
        const std::wstring &title);

    static bool IsValidNoteBundle(const std::filesystem::path &path);
};
