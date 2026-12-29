#include "appchronoskymediauploadblob.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace AtProtocolInterface {

AppChronoskyMediaUploadBlob::AppChronoskyMediaUploadBlob(QObject *parent)
    : AccessAtProtocol { parent }, m_size(0)
{
    m_compressor.moveToThread(&m_thread);

    connect(this, &AppChronoskyMediaUploadBlob::compress, &m_compressor,
            &ImageCompressor::compress);
    connect(&m_compressor, &ImageCompressor::compressed, this,
            &AppChronoskyMediaUploadBlob::compressed);

    m_thread.start();
}

AppChronoskyMediaUploadBlob::~AppChronoskyMediaUploadBlob()
{
    m_thread.exit();
    m_thread.wait();
}

void AppChronoskyMediaUploadBlob::uploadBlob(const QString &path, int image_size_limit,
                                             bool keep_format)
{
    if (image_size_limit <= 0 || image_size_limit > IMAGE_SIZE_LIMIT) {
        image_size_limit = IMAGE_SIZE_LIMIT;
    }
    emit compress(path, image_size_limit, keep_format);
}

QString AppChronoskyMediaUploadBlob::cid() const
{
    return m_cid;
}

QString AppChronoskyMediaUploadBlob::mimeType() const
{
    return m_mimeType;
}

int AppChronoskyMediaUploadBlob::size() const
{
    return m_size;
}

QSize AppChronoskyMediaUploadBlob::aspectRatio() const
{
    return m_aspectRatio;
}

void AppChronoskyMediaUploadBlob::compressed(const QString &path, const QSize &aspect_ratio)
{
    m_aspectRatio = aspect_ratio;
    appendRawHeader(QStringLiteral("atproto-proxy"),
                    QStringLiteral("did:web:api.chronosky.app#scheduler_api"));
    postWithImage(QStringLiteral("xrpc/app.chronosky.media.uploadBlob"), path);
}

bool AppChronoskyMediaUploadBlob::parseJson(bool success, const QString reply_json)
{
    const QJsonObject json_blob =
            QJsonDocument::fromJson(reply_json.toUtf8()).object().value("blob").toObject();
    const QString cid = json_blob.value("ref").toObject().value("$link").toString();
    const QString mime_type = json_blob.value("mimeType").toString();
    if (cid.isEmpty() || mime_type.isEmpty()) {
        return false;
    }
    m_cid = cid;
    m_mimeType = mime_type;
    m_size = json_blob.value("size").toInt();

    return success;
}

}
