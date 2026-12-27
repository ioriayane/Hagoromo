#ifndef APPCHRONOSKYMEDIAUPLOADBLOB_H
#define APPCHRONOSKYMEDIAUPLOADBLOB_H

#include "atprotocol/accessatprotocol.h"
#include "content/imagecompressor.h"

#include <QSize>
#include <QThread>

namespace AtProtocolInterface {

// 予約投稿に添付する画像をChronoskyにアップロードする(PDS経由)
// 返されたblobはPDSではなくChronoskyに保存され、予約投稿の公開時にPDSへ転送される
class AppChronoskyMediaUploadBlob : public AccessAtProtocol
{
    Q_OBJECT

public:
    explicit AppChronoskyMediaUploadBlob(QObject *parent = nullptr);
    ~AppChronoskyMediaUploadBlob();

    // Chronoskyの上限は2,000,000バイト
    static const int IMAGE_SIZE_LIMIT = 2000000;

    void uploadBlob(const QString &path, int image_size_limit, bool keep_format = false);

    QString cid() const;
    QString mimeType() const;
    int size() const;
    QSize aspectRatio() const;

public slots:
    void compressed(const QString &path, const QSize &aspect_ratio);

signals:
    void compress(const QString &path, int image_size_limit, bool keep_format);

private:
    virtual bool parseJson(bool success, const QString reply_json);

    ImageCompressor m_compressor;
    QThread m_thread;

    QString m_cid;
    QString m_mimeType;
    int m_size;
    QSize m_aspectRatio;
};

}

#endif // APPCHRONOSKYMEDIAUPLOADBLOB_H
