#pragma once
#include <string>
#include <optional>
#include <filesystem>
#include <QString>

class DocumentLoader
{
public:
    // 读取整个文件。打开或读取失败时返回 std::nullopt，
    // 与「文件存在但内容为空」（返回空字符串）区分开；errorMessage 非空时写入失败原因。
    static std::optional<std::string> Load(const std::filesystem::path &path,
                                           QString *errorMessage = nullptr);

    // 编辑器按 UTF-8 处理文本。把读到的原始字节转换为 UTF-8：
    // 带 UTF-16 BOM 的按 UTF-16 解码；合法的 UTF-8（含纯 ASCII、带 UTF-8 BOM）原样返回；
    // 其余按系统默认编码（中文 Windows 上为 GBK）解码。
    // 发生了转换时 detectedEncoding 写入原编码名称，否则置空。
    // 不转换就把 GBK 字节当 UTF-8 编辑，第一次保存时中文会变成乱码。
    static std::string ToUtf8(const std::string &raw, QString *detectedEncoding = nullptr);

    static bool Exists(const std::filesystem::path &path);
};
