#ifndef POSTEDIT_H
#define POSTEDIT_H

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// 投稿後の編集で使う処理
// 仕様は docs/design/post_edit.md を参照
namespace PostEdit {

// AppViewが編集を受け付ける時間(1stparty/atprotoのpost-edit.tsのPOST_EDIT_WINDOW_MSと同じ)
const qint64 EDIT_WINDOW_MSEC = 5 * 60 * 1000;
// 通信の遅れを見込んで早めに締め切る時間
const qint64 DEADLINE_MARGIN_MSEC = 15 * 1000;
const int MAX_TEXT_LENGTH = 300;
const int MAX_TEXT_BYTES = 3000;

const QString ERROR_EXPIRED = QStringLiteral("PostEditExpired");
const QString ERROR_CHANGED = QStringLiteral("PostEditChanged");
const QString ERROR_FACET_CHANGED = QStringLiteral("PostEditFacetChanged");
const QString ERROR_NOT_ACCEPTED = QStringLiteral("PostEditNotAccepted");
const QString ERROR_UNCONFIRMED = QStringLiteral("PostEditUnconfirmed");
const QString ERROR_INVALID = QStringLiteral("PostEditInvalid");

struct FacetUpdate
{
    QJsonArray facets; // 配列の順序は元のまま
    QStringList missing; // 編集後の本文で見つからない文字列
    bool valid = true; // 元のindexが本文の範囲を指しているか
};

struct EditedRecord
{
    QString error_code; // 空なら成功
    QJsonObject record;
};

// 編集の締め切りまでの時間(ミリ秒)。過ぎているか、日時が不正なら0
qint64 remainingTime(const QString &indexed_at, const QDateTime &now);

// ファセットのindexを編集後の本文に合わせる
FacetUpdate updateFacets(const QString &old_text, const QJsonArray &facets,
                         const QString &new_text);
// 編集で追加されたURL・メンション・タグ(リンクにならない文字列)
QStringList unlinkedTexts(const QString &old_text, const QJsonArray &facets,
                          const QString &new_text);

QStringList languages(const QJsonObject &record);
QStringList imageAlts(const QJsonObject &record);
// 元のレコードの本文・言語・画像のALTだけを差し替える
EditedRecord makeRecord(const QJsonObject &original, const QString &text, const QStringList &langs,
                        const QStringList &alts);

// PDSとAppViewの内容がそろっていることを確認できなかったポスト
// アプリを終了するまで編集できないようにする
void addUnconfirmed(const QString &uri);
bool isUnconfirmed(const QString &uri);

}

#endif // POSTEDIT_H
