// Oyunun karesini Qt Quick sahnesinde çizen öğe. MVP: yazılım çekirdekleri;
// kare QImage'e sarılıp dokuya yükleniyor. GPU çekirdekleri için bu öğe
// QNativeInterface::QSGOpenGLTexture::fromNative ile FBO dokusunu alacak.
#pragma once

#include <QQuickItem>
#include <QImage>
#include "core_host.h"

#include "session.h"

class RetroView : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Session *session READ session WRITE setSession NOTIFY sessionChanged)
    Q_PROPERTY(ScaleMode scaleMode READ scaleMode WRITE setScaleMode NOTIFY scaleModeChanged)
public:
    enum ScaleMode { Integer, Aspect, Stretch };
    Q_ENUM(ScaleMode)

    explicit RetroView(QQuickItem *parent = nullptr);

    Session *session() const { return m_session; }
    void setSession(Session *s);
    ScaleMode scaleMode() const { return m_mode; }
    void setScaleMode(ScaleMode m);

    // Oyun içi menüdeki küçük resimler ve ekran görüntüsü için son kare
    Q_INVOKABLE QImage lastFrame() const { return m_image; }

    // Saf geometri: test edilebilir olsun diye statik
    static QRectF targetRect(QSizeF view, QSize frame, double aspect, ScaleMode mode);

signals:
    void sessionChanged();
    void scaleModeChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    Session *m_session = nullptr;
    ScaleMode m_mode = Integer;
    konsolos::VideoFrame m_frame;
    QImage m_image;
};
