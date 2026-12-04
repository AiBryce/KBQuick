#pragma once
#include <string>
#include <filesystem>
#include <functional>
#include <QString>

class DocumentSaver
{
public:
    DocumentSaver();

    // 原子保存：先写入同目录下的临时文件并刷到磁盘，全部成功后才替换目标文件。
    // 任一步失败都返回 false，目标文件保持原样；errorMessage 非空时写入失败原因。
    bool Save(const std::filesystem::path &path, const std::string &content,
              QString *errorMessage = nullptr);

    void MarkDirty();

    void SetAutoSaveEnabled(bool enabled);

    bool IsDirty() const;

    std::filesystem::path GetLastSavePath() const;

private:
    bool dirty_;
    bool auto_save_enabled_;
    std::filesystem::path last_save_path_;
};
