#include "preview/CmarkGfmRenderer.h"
#include "storage/AssetImporter.h"
#include <cmark-gfm.h>
#include <cmark-gfm-core-extensions.h>
#include <cmark-gfm-extension_api.h>
#include <QDebug>
#include <QRegularExpression>
#include <QVector>

static const char *kGfmExtensions[] = {
    "autolink",
    "strikethrough",
    "table",
    "tagfilter",
    "tasklist",
    nullptr};

static QVector<cmark_syntax_extension *> &cachedExtensions()
{
    static QVector<cmark_syntax_extension *> exts;
    static bool registered = false;
    if (!registered)
    {

        cmark_gfm_core_extensions_ensure_registered();

        for (int i = 0; kGfmExtensions[i]; ++i)
        {
            cmark_syntax_extension *ext = cmark_find_syntax_extension(kGfmExtensions[i]);
            if (ext)
            {
                exts.append(ext);
            }
            else
            {
                qWarning() << "cmark-gfm extension not found:" << kGfmExtensions[i];
            }
        }
        registered = true;
    }
    return exts;
}

// 判定 src 是否指向视频：只看扩展名（不读 alt），
// 先剥离 ?query / #fragment，大小写不敏感。
// 扩展名集合复用 AssetImporter::IsVideoExtension()，保证与落盘判定单一来源。
static bool isVideoSrc(const QString &src)
{
    QString path = src;
    const int cut = path.indexOf(QRegularExpression(QStringLiteral("[?#]")));
    if (cut >= 0)
        path.truncate(cut);

    const int dot = path.lastIndexOf(QLatin1Char('.'));
    if (dot < 0)
        return false;

    return AssetImporter::IsVideoExtension(path.mid(dot + 1));
}

// 把 cmark 产出的 <img> 标签中 src 命中视频集合的，改写成 <video>；
// 其余标签（含 alt）原样保留，标签之间的原文也全部保留。
static QByteArray rewriteVideoImages(const QByteArray &fragmentUtf8)
{
    static const QRegularExpression kImgTag(QStringLiteral("<img\\b[^>]*>"));
    static const QRegularExpression kSrcAttr(QStringLiteral("\\bsrc=\"([^\"]*)\""));

    const QString html = QString::fromUtf8(fragmentUtf8);
    QString out;
    int pos = 0;

    auto it = kImgTag.globalMatch(html);
    while (it.hasNext())
    {
        const auto m = it.next();
        out += html.mid(pos, m.capturedStart() - pos); // 保留标签之间的原文

        const QString tag = m.captured(0);
        const auto srcM = kSrcAttr.match(tag);
        const QString src = srcM.hasMatch() ? srcM.captured(1) : QString();

        if (!src.isEmpty() && isVideoSrc(src))
            out += QStringLiteral(
                       "<video controls preload=\"metadata\" src=\"%1\"></video>")
                       .arg(src);
        else
            out += tag; // 普通图片原样保留

        pos = m.capturedEnd();
    }
    out += html.mid(pos);
    return out.toUtf8();
}

QByteArray CmarkGfmRenderer::convertToFragmentUtf8(const QByteArray &markdownUtf8)
{
    QVector<cmark_syntax_extension *> &exts = cachedExtensions();

    int options = CMARK_OPT_DEFAULT | CMARK_OPT_UNSAFE | CMARK_OPT_VALIDATE_UTF8;

    cmark_parser *parser = cmark_parser_new(options);

    for (auto *ext : exts)
    {
        cmark_parser_attach_syntax_extension(parser, ext);
    }

    cmark_parser_feed(parser, markdownUtf8.constData(), markdownUtf8.size());

    cmark_node *doc = cmark_parser_finish(parser);

    cmark_llist *extensions = cmark_parser_get_syntax_extensions(parser);

    char *html = cmark_render_html(doc, options, extensions);

    QByteArray result(html);
    result = rewriteVideoImages(result); // 视频后处理：<img src="x.mp4"> → <video>

    free(html);
    cmark_node_free(doc);
    cmark_parser_free(parser);

    return result;
}

QString CmarkGfmRenderer::convertToFragment(const QString &markdown)
{

    QByteArray utf8 = markdown.toUtf8();
    QByteArray result = convertToFragmentUtf8(utf8);
    return QString::fromUtf8(result);
}
