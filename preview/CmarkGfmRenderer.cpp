#include "preview/CmarkGfmRenderer.h"
#include <cmark-gfm.h>
#include <cmark-gfm-core-extensions.h>
#include <cmark-gfm-extension_api.h>
#include <QDebug>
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
