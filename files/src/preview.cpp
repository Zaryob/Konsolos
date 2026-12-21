#include "preview.h"

#include "dirmodel.h"

#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QStringDecoder>

namespace konsolosfiles {
namespace {

constexpr qint64 kTextLimit = 64 * 1024;

bool isValidUtf8(const QByteArray &data)
{
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    (void)decoder.decode(data);
    return !decoder.hasError();
}

} // namespace

Preview Preview::forFile(const QString &path)
{
    Preview preview;

    const QFileInfo info(path);
    if (!info.exists()) {
        preview.kind = QStringLiteral("other");
        return preview;
    }

    preview.sizeText = formatSizeText(info.isDir() ? 0 : info.size(), info.isDir());

    QMimeDatabase database;
    const QMimeType mime = database.mimeTypeForFile(info, QMimeDatabase::MatchExtension);
    preview.mimeComment = mime.comment();

    if (info.isDir()) {
        preview.kind = QStringLiteral("other");
        return preview;
    }

    const bool image = mime.name().startsWith(QLatin1String("image/"));
    const bool plainText = mime.inherits(QStringLiteral("text/plain"));

    if (info.size() > 0) {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly)) {
            const QByteArray data = file.read(kTextLimit);
            if (!data.contains('\0') && (plainText || isValidUtf8(data))) {
                QStringDecoder decoder(QStringDecoder::Utf8,
                                       QStringConverter::Flag::Stateless);
                const QString text = decoder.decode(data);
                if (!decoder.hasError()) {
                    preview.text = text;
                    preview.kind = QStringLiteral("text");
                    return preview;
                }
            }
        }
    }

    preview.kind = image ? QStringLiteral("image") : QStringLiteral("other");
    return preview;
}

} // namespace konsolosfiles
