#pragma once

#include <QString>

namespace pt35files {

struct Preview {
    QString kind;
    QString text;
    QString mimeComment;
    QString sizeText;

    static Preview forFile(const QString &path);
};

} // namespace pt35files
