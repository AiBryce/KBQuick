#pragma once
#include <string>
#include <filesystem>
#include <functional>

class DocumentSaver
{
public:
    DocumentSaver();

    void Save(const std::filesystem::path &path, const std::string &content);

    void MarkDirty();

    void SetAutoSaveEnabled(bool enabled);

    bool IsDirty() const;

    std::filesystem::path GetLastSavePath() const;

private:
    bool dirty_;
    bool auto_save_enabled_;
    std::filesystem::path last_save_path_;
};
