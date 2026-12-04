#include "DocumentSaver.h"
#include <QDir>
#include <QSaveFile>

DocumentSaver::DocumentSaver()
    : dirty_(false), auto_save_enabled_(true)
{
}

bool DocumentSaver::Save(const std::filesystem::path &path, const std::string &content,
                         QString *errorMessage)
{

    QString dirPath = QString::fromStdWString(path.parent_path().wstring());
    if (!QDir(dirPath).exists())
    {
        QDir().mkpath(dirPath);
    }

    // QSaveFile 先写同目录的临时文件，commit() 时刷盘并替换目标文件。
    // 打开失败、写入不完整（如磁盘已满）、替换失败（如目标文件被其他程序占用）
    // 都会返回 false，临时文件被丢弃，原文件保持不变。
    QSaveFile file(QString::fromStdWString(path.wstring()));
    if (!file.open(QIODevice::WriteOnly))
    {
        if (errorMessage)
            *errorMessage = file.errorString();
        return false;
    }

    const qint64 size = static_cast<qint64>(content.size());
    if (file.write(content.data(), size) != size)
    {
        // 先取错误信息：cancelWriting() 会把它改写成"已取消"
        if (errorMessage)
            *errorMessage = file.errorString();
        file.cancelWriting();
        return false;
    }

    if (!file.commit())
    {
        if (errorMessage)
            *errorMessage = file.errorString();
        return false;
    }

    dirty_ = false;
    last_save_path_ = path;
    return true;
}

void DocumentSaver::MarkDirty()
{
    dirty_ = true;
}

void DocumentSaver::SetAutoSaveEnabled(bool enabled)
{
    auto_save_enabled_ = enabled;
}

bool DocumentSaver::IsDirty() const
{
    return dirty_;
}

std::filesystem::path DocumentSaver::GetLastSavePath() const
{
    return last_save_path_;
}
