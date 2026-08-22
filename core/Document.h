#pragma once
#include <filesystem>
#include <string>
#include <functional>

class Document
{
public:
    using TextProvider = std::function<std::string()>;

    Document();

    std::string Text() const;

    void LoadContent(const std::string &text);

    void SetTextProvider(TextProvider provider);

    void ReleaseInitialContent();

    void SetPath(const std::filesystem::path &path);

    std::filesystem::path GetPath() const;

    bool IsDirty() const { return dirty_; }

    void MarkClean();

    void MarkDirty();

private:
    std::string initial_content_;
    std::filesystem::path doc_path_;
    bool dirty_ = false;
    TextProvider text_provider_;
};
