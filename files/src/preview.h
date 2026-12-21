#pragma once

#include <QString>

namespace konsolosfiles {

struct Preview {
    QString kind;
    QString text;
    QString mimeComment;
    QString sizeText;

    static Preview forFile(const QString &path);
};

} // namespace konsolosfiles
