#ifndef STANDARDDOCUMENTITEM_H
#define STANDARDDOCUMENTITEM_H

#include "atprotocol/lexicons.h"

#include <QString>

// Standard.siteのドキュメント1件分
// 取得方法(listRecords、リアルタイムフィードなど)に依存しない形で保持する
struct StandardDocumentItem
{
    QString uri;
    QString cid;
    QString did; // ドキュメントを所有しているアカウント
    QString serviceEndpoint; // レコードを取得したPDS(空は自分のPDS)
    AtProtocolType::SiteStandardDocument::Main record;
};

// Standard.siteのpublication1件分
struct StandardPublicationItem
{
    QString uri;
    QString cid;
    QString did; // publicationを所有しているアカウント
    QString serviceEndpoint; // レコードを取得したPDS(空は自分のPDS)
    AtProtocolType::SiteStandardPublication::Main record;
};

#endif // STANDARDDOCUMENTITEM_H
