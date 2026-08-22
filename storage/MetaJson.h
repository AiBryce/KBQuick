#pragma once
#include <string>
#include <filesystem>
#include <cstdint>

struct DocumentMeta
{
    std::string title;
    int64_t created_at;
    int64_t updated_at;
    int version;
};

class MetaJson
{
public:
    static DocumentMeta Load(const std::filesystem::path &meta_path);

    static void Save(const std::filesystem::path &meta_path, const DocumentMeta &meta);

    static DocumentMeta Create(const std::string &title);
};
