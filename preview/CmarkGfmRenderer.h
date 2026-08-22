#pragma once
#include <QString>
#include <QByteArray>

class CmarkGfmRenderer
{
public:
    static QString convertToFragment(const QString &markdown);

    static QByteArray convertToFragmentUtf8(const QByteArray &markdownUtf8);
};
