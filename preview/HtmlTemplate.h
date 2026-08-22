#pragma once
#include <QString>
#include <QByteArray>

class HtmlTemplate
{
public:
    static QString wrap(const QString &bodyHtml,
                        const QString &documentPath = {});

    static QByteArray wrapUtf8(const QByteArray &bodyHtmlUtf8,
                               const QString &documentPath = {});
};
