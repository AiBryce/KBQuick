#pragma once
#include <filesystem>
#include <string>

class DocumentInitializer
{
public:
    static constexpr const char *kBundleExtension = ".kbqnote";

    // 在 parent_dir 下新建 "<title>.kbqnote" 文档目录。
    // 目标已存在或任一步创建/写入失败时抛出 std::runtime_error（what() 为 UTF-8），
    // 绝不覆盖已有内容，并清理本次新建的部分。
    static std::filesystem::path CreateNoteBundle(
        const std::filesystem::path &parent_dir,
        const std::wstring &title);

    static bool IsValidNoteBundle(const std::filesystem::path &path);
};
