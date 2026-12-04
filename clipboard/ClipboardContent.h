#pragma once
#include <QMimeData>
#include <QString>
#include <QStringList>

// 剪贴板内容归类。剪贴板历史（ClipboardMonitor）和编辑器粘贴（MediaEditor）共用这里的判断，
// 保证同一份剪贴板内容在两处归为同一类：历史里记成图片的，粘贴时也按图片处理。
namespace ClipboardContent
{
    // 是否把剪贴板内容当作图片处理。
    // Excel/Word 等 Office 程序复制时会同时放入文本和内容的图片，这时用户要的是文本：
    // 同时有非空文本、且带 RTF 或 CSV 格式的，视为 Office 内容，按文本处理。
    // 浏览器"复制图片"、截图工具不会带这两种格式，有图片就按图片处理。
    inline bool PrefersImage(const QMimeData *md)
    {
        if (!md || !md->hasImage())
            return false;
        if (!md->hasText() || md->text().trimmed().isEmpty())
            return true;

        const QStringList formats = md->formats();
        for (const QString &f : formats)
        {
            if (f.contains(QLatin1String("Rich Text Format"), Qt::CaseInsensitive) ||
                f.contains(QLatin1String("Csv"), Qt::CaseInsensitive))
            {
                return false;
            }
        }
        return true;
    }
}
