#include <QtTest>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "account/accountmanager.h"
#include "content/postedit.h"
#include "http/simplehttpserver.h"
#include "operation/posteditoperator.h"
#include "timeline/anyfeedlistmodel.h"
#include "timeline/timelinelistmodel.h"

namespace {
const QString DID = QStringLiteral("did:plc:editor");
const QString URI = QStringLiteral("at://did:plc:editor/app.bsky.feed.post/p1");

// 内容が同じなら同じcidになる
QString makeCid(const QJsonObject &record)
{
    return "cid-"
            + QCryptographicHash::hash(QJsonDocument(record).toJson(QJsonDocument::Compact),
                                       QCryptographicHash::Md5)
                      .toHex();
}

QString timeText(int offset_sec)
{
    return QDateTime::currentDateTimeUtc().addSecs(offset_sec).toString(Qt::ISODateWithMs);
}

QJsonObject makeFacet(const QString &text, const QString &target, const QString &type, int from = 0)
{
    const int pos = text.indexOf(target, from);
    const int start = text.left(pos).toUtf8().size();
    return QJsonObject {
        { "index",
          QJsonObject { { "byteStart", start },
                        { "byteEnd", start + static_cast<int>(target.toUtf8().size()) } } },
        { "features",
          QJsonArray { QJsonObject { { "$type", "app.bsky.richtext.facet#" + type },
                                     { "value", target } } } },
    };
}

QString facetText(const QString &text, const QJsonValue &facet)
{
    const QJsonObject index = facet.toObject().value("index").toObject();
    const int start = index.value("byteStart").toInt();
    return QString::fromUtf8(text.toUtf8().mid(start, index.value("byteEnd").toInt() - start));
}

QJsonObject makeRecordJson(const QString &text)
{
    return QJsonObject { { "$type", "app.bsky.feed.post" },
                         { "text", text },
                         { "createdAt", "2026-12-18T00:00:00.000Z" },
                         { "langs", QJsonArray { "ja" } },
                         { "via", "Hagoromo" } };
}

QJsonObject makePostView(const QString &uri, const QString &cid, const QString &text,
                         const QString &indexed_at, const QString &edited_at = QString())
{
    QJsonObject view { { "uri", uri },
                       { "cid", cid },
                       { "author",
                         QJsonObject { { "did", uri.split("/").at(2) },
                                       { "handle", "editor.bsky.social" } } },
                       { "record", makeRecordJson(text) },
                       { "indexedAt", indexed_at } };
    if (!edited_at.isEmpty()) {
        view.insert("editedAt", edited_at);
    }
    return view;
}
}

// PDSとAppViewの代わり
class EditServer : public SimpleHttpServer
{
public:
    enum class PutAction {
        Write,
        InvalidSwap,
        WriteAndFail, // 書き込むがエラーを返す
        FailOnly,
        WriteOtherAndFail, // 別の内容を書き込んでエラーを返す
    };
    struct PutRequest
    {
        QString swap_cid;
        QJsonObject record;
    };

    void reset(const QJsonObject &new_record)
    {
        record = new_record;
        app_view_cid = makeCid(record);
        puts.clear();
        put_actions.clear();
        get_posts_count = 0;
        apply_after = -1;
        apply_after_put = -1;
        fail_get_record_from = -1;
        fail_get_posts = false;
        post_deleted = false;
        get_record_count = 0;
    }

    bool handleRequest(const QHttpServerRequest &request, QHttpServerResponder &responder) override
    {
        const QString endpoint = request.url().fileName();
        if (endpoint == "com.atproto.repo.getRecord") {
            get_record_count++;
            if (fail_get_record_from >= 0 && get_record_count >= fail_get_record_from) {
                write(responder, QJsonObject { { "error", "InternalServerError" } }, 500);
            } else {
                write(responder,
                      QJsonObject {
                              { "uri", URI }, { "cid", makeCid(record) }, { "value", record } });
            }
        } else if (endpoint == "com.atproto.repo.putRecord") {
            putRecord(QJsonDocument::fromJson(request.body()).object(), responder);
        } else if (endpoint == "app.bsky.feed.getPosts") {
            getPosts(responder);
        } else if (endpoint == "app.bsky.feed.getTimeline") {
            write(responder, QJsonObject { { "feed", timeline } });
        } else if (endpoint == "com.atproto.repo.listRecords") {
            write(responder, QJsonObject { { "records", records } });
        } else {
            write(responder, QJsonObject { { "preferences", QJsonArray() } });
        }
        return true;
    }

    QJsonObject record; // PDSの内容
    QString app_view_cid;
    QList<PutRequest> puts;
    QList<PutAction> put_actions; // 足りない分はWrite
    int get_posts_count = 0;
    int get_record_count = 0;
    int apply_after = -1; // この回数のgetPostsで最初の編集を反映する
    int apply_after_put = -1; // この回数のputRecordで最初の編集を反映する
    int fail_get_record_from = -1;
    bool fail_get_posts = false;
    bool post_deleted = false;

    QJsonArray timeline;
    QJsonArray records;
    QJsonArray posts; // 空でなければgetPostsの応答にする

private:
    void write(QHttpServerResponder &responder, const QJsonObject &json, int status = 200)
    {
        responder.write(QJsonDocument(json).toJson(QJsonDocument::Compact), "application/json",
                        static_cast<QHttpServerResponder::StatusCode>(status));
    }

    void putRecord(const QJsonObject &body, QHttpServerResponder &responder)
    {
        const PutRequest put = { body.value("swapRecord").toString(),
                                 body.value("record").toObject() };
        const PutAction action = put_actions.value(puts.count(), PutAction::Write);
        puts.append(put);
        if (action == PutAction::InvalidSwap || put.swap_cid != makeCid(record)) {
            write(responder, QJsonObject { { "error", "InvalidSwap" }, { "message", "swap" } },
                  400);
            return;
        }
        if (action == PutAction::WriteOtherAndFail) {
            record = makeRecordJson("other");
        } else if (action != PutAction::FailOnly) {
            record = put.record;
        }
        if (puts.count() == apply_after_put) {
            app_view_cid = makeCid(puts.first().record);
        }
        if (action == PutAction::Write) {
            write(responder, QJsonObject { { "uri", URI }, { "cid", makeCid(record) } });
        } else {
            write(responder, QJsonObject { { "error", "InternalServerError" } }, 500);
        }
    }

    void getPosts(QHttpServerResponder &responder)
    {
        get_posts_count++;
        if (fail_get_posts) {
            write(responder, QJsonObject { { "error", "InternalServerError" } }, 500);
            return;
        }
        if (!posts.isEmpty()) {
            write(responder, QJsonObject { { "posts", posts } });
            return;
        }
        if (get_posts_count == apply_after) {
            app_view_cid = makeCid(puts.first().record);
        }
        write(responder,
              QJsonObject { { "posts",
                              post_deleted ? QJsonArray()
                                           : QJsonArray { makePostView(URI, app_view_cid, "text",
                                                                       timeText(0)) } } });
    }
};

class postedit_test : public QObject
{
    Q_OBJECT

public:
    postedit_test();

private slots:
    void cleanupTestCase();
    void test_remainingTime();
    void test_updateFacets_data();
    void test_updateFacets();
    void test_updateFacets_order();
    void test_updateFacets_invalidIndex();
    void test_unlinkedTexts();
    void test_makeRecord();
    void test_makeRecord_alts_data();
    void test_makeRecord_alts();
    void test_load_changed();
    void test_save_data();
    void test_save();
    void test_save_expired();
    void test_replacePost();
    void test_replacePost_repost();
    void test_reloadPost();
    void test_canEditPost_data();
    void test_canEditPost();
    void test_anyFeed();

private:
    void getLatest(TimelineListModel &model);

    EditServer m_server;
    QString m_uuid;
};

postedit_test::postedit_test()
{
    QCoreApplication::setOrganizationName(QStringLiteral("relog"));
    QCoreApplication::setApplicationName(QStringLiteral("Hagoromo_unittest"));

    const quint16 port = m_server.listen(QHostAddress::LocalHost, 0);
    m_uuid = AccountManager::getInstance()->updateAccount(
            QString(), QString("http://127.0.0.1:%1").arg(port), "id", "pass", DID,
            "editor.bsky.social", "email", "accessJwt", "refreshJwt", true);
}

void postedit_test::cleanupTestCase()
{
    AccountManager::getInstance()->removeAccount(m_uuid);
}

void postedit_test::getLatest(TimelineListModel &model)
{
    QVERIFY(model.getLatest());
    QTRY_VERIFY_WITH_TIMEOUT(!model.running(), 10 * 1000);
}

void postedit_test::test_remainingTime()
{
    const QString indexed_at = "2026-12-18T00:00:00.000Z";
    const QDateTime indexed_time = QDateTime::fromString(indexed_at, Qt::ISODateWithMs);
    QCOMPARE(PostEdit::remainingTime(indexed_at, indexed_time), 285 * 1000);
    QCOMPARE(PostEdit::remainingTime(indexed_at, indexed_time.addSecs(284)), 1000);
    QCOMPARE(PostEdit::remainingTime(indexed_at, indexed_time.addSecs(285)), 0);
    QCOMPARE(PostEdit::remainingTime(indexed_at, indexed_time.addSecs(400)), 0);
    QCOMPARE(PostEdit::remainingTime("", indexed_time), 0);
}

void postedit_test::test_updateFacets_data()
{
    QTest::addColumn<QString>("old_text");
    QTest::addColumn<QString>("target");
    QTest::addColumn<QString>("type");
    QTest::addColumn<QString>("new_text");
    QTest::addColumn<int>("position"); // -1は見つからない

    QTest::newRow("multibyte") << "あ #abc"
                               << "#abc"
                               << "tag"
                               << "😀日本語 #abc" << 6;
    QTest::newRow("removed") << "a #abc"
                             << "#abc"
                             << "tag"
                             << "a" << -1;
    QTest::newRow("longer tag") << "a #abc"
                                << "#abc"
                                << "tag"
                                << "a #abcd" << -1;
    QTest::newRow("longer japanese tag") << "a #日本"
                                         << "#日本"
                                         << "tag"
                                         << "a #日本語" << -1;
    QTest::newRow("tag and punctuation") << "a #abc"
                                         << "#abc"
                                         << "tag"
                                         << "#abc." << 0;
    QTest::newRow("skip longer tag") << "#abc"
                                     << "#abc"
                                     << "tag"
                                     << "#abcd #abc" << 6;
    QTest::newRow("link before japanese") << "https://a.com"
                                          << "https://a.com"
                                          << "link"
                                          << "見てhttps://a.comです" << 2;
    QTest::newRow("link and period") << "https://a.com"
                                     << "https://a.com"
                                     << "link"
                                     << "See https://a.com." << 4;
    QTest::newRow("longer link path") << "https://a.com"
                                      << "https://a.com"
                                      << "link"
                                      << "https://a.com/b" << -1;
    QTest::newRow("longer mention") << "@a.bsky.social"
                                    << "@a.bsky.social"
                                    << "mention"
                                    << "@a.bsky.social.jp" << -1;
    QTest::newRow("same neighbor as original") << "xlinky"
                                               << "link"
                                               << "link"
                                               << "1 xlinky" << 3;
}

void postedit_test::test_updateFacets()
{
    QFETCH(QString, old_text);
    QFETCH(QString, target);
    QFETCH(QString, type);
    QFETCH(QString, new_text);
    QFETCH(int, position);

    const QJsonObject facet = makeFacet(old_text, target, type);
    const PostEdit::FacetUpdate update =
            PostEdit::updateFacets(old_text, QJsonArray { facet }, new_text);
    QVERIFY(update.valid);
    if (position < 0) {
        QCOMPARE(update.missing, QStringList() << target);
        return;
    }
    QVERIFY(update.missing.isEmpty());
    QCOMPARE(update.facets.count(), 1);
    const QJsonObject updated = update.facets.first().toObject();
    QCOMPARE(facetText(new_text, updated), target);
    QCOMPARE(updated.value("index").toObject().value("byteStart").toInt(),
             static_cast<int>(new_text.left(position).toUtf8().size()));
    QCOMPARE(updated.value("features"), facet.value("features"));
}

void postedit_test::test_updateFacets_order()
{
    // 配列の順序は本文の順序と異なる場合がある
    const QString old_text = "#x @a.com #x";
    const QJsonArray facets { makeFacet(old_text, "#x", "tag", 5), makeFacet(old_text, "#x", "tag"),
                              makeFacet(old_text, "@a.com", "mention") };
    const QString new_text = "@a.com #x / #x";
    const PostEdit::FacetUpdate update = PostEdit::updateFacets(old_text, facets, new_text);
    QVERIFY(update.missing.isEmpty());
    const auto start = [&](int i) {
        return update.facets.at(i).toObject().value("index").toObject().value("byteStart").toInt();
    };
    QCOMPARE(update.facets.count(), 3);
    QCOMPARE(start(0), 12);
    QCOMPARE(start(1), 7);
    QCOMPARE(start(2), 0);

    // 片方だけ消した
    QCOMPARE(PostEdit::updateFacets(old_text, facets, "@a.com #x").missing, QStringList() << "#x");

    // リンクになっていない同じ文字列があるときは、元の出現順に対応させる
    const QString old_link = "here and here";
    const PostEdit::FacetUpdate link = PostEdit::updateFacets(
            old_link, QJsonArray { makeFacet(old_link, "here", "link", 5) }, "here or here");
    QCOMPARE(link.facets.first().toObject().value("index").toObject().value("byteStart").toInt(),
             8);
}

void postedit_test::test_updateFacets_invalidIndex()
{
    const auto isValid = [](int start, int end) {
        const QJsonObject facet { { "index",
                                    QJsonObject { { "byteStart", start }, { "byteEnd", end } } } };
        return PostEdit::updateFacets("あいう", QJsonArray { facet }, "あいうえ").valid;
    };
    QVERIFY(isValid(0, 3));
    QVERIFY(!isValid(0, 100));
    QVERIFY(!isValid(1, 3));
    QVERIFY(!isValid(3, 3));
    QVERIFY(!isValid(-1, 3));
}

void postedit_test::test_unlinkedTexts()
{
    const QString old_text = "#abc @nobody.example";
    const QJsonArray facets { makeFacet(old_text, "#abc", "tag") };
    // 元からリンクになっていない文字列は除く
    QCOMPARE(PostEdit::unlinkedTexts(old_text, facets, old_text), QStringList());
    QCOMPARE(PostEdit::unlinkedTexts(old_text, facets, old_text + " #x #y https://b.com @c.com"),
             QStringList() << "#x"
                           << "#y"
                           << "https://b.com"
                           << "@c.com");
}

void postedit_test::test_makeRecord()
{
    QJsonObject original = makeRecordJson("a #abc");
    original.insert("facets", QJsonArray { makeFacet("a #abc", "#abc", "tag") });
    original.insert("unknownField", QJsonObject { { "value", 1 } });
    const QStringList langs = QStringList() << "ja";

    // 本文
    PostEdit::EditedRecord edited =
            PostEdit::makeRecord(original, "bcd #abc", langs, QStringList());
    QCOMPARE(edited.error_code, QString());
    QJsonObject expected = original;
    expected.insert("text", "bcd #abc");
    expected.insert("facets", QJsonArray { makeFacet("bcd #abc", "#abc", "tag") });
    QCOMPARE(edited.record, expected);

    // 言語だけ
    edited = PostEdit::makeRecord(original, "a #abc", QStringList(), QStringList());
    expected = original;
    expected.remove("langs");
    QCOMPARE(edited.record, expected);

    // エラー
    const auto errorCode = [&](const QString &text) {
        return PostEdit::makeRecord(original, text, langs, QStringList()).error_code;
    };
    QCOMPARE(errorCode("a #abc"), PostEdit::ERROR_INVALID);
    QCOMPARE(errorCode("a"), PostEdit::ERROR_FACET_CHANGED);
    QCOMPARE(errorCode("#abc " + QString(295, 'a')), QString());
    QCOMPARE(errorCode("#abc " + QString(296, 'a')), PostEdit::ERROR_INVALID);
    QCOMPARE(PostEdit::makeRecord(makeRecordJson("a"), " ", langs, QStringList()).error_code,
             PostEdit::ERROR_INVALID);
}

void postedit_test::test_makeRecord_alts_data()
{
    QTest::addColumn<QString>("type");
    QTest::addColumn<QString>("key");
    QTest::addColumn<bool>("with_record");

    QTest::newRow("images") << "app.bsky.embed.images"
                            << "images" << false;
    QTest::newRow("gallery") << "app.bsky.embed.gallery"
                             << "items" << false;
    QTest::newRow("images with record") << "app.bsky.embed.images"
                                        << "images" << true;
    QTest::newRow("gallery with record") << "app.bsky.embed.gallery"
                                         << "items" << true;
}

void postedit_test::test_makeRecord_alts()
{
    QFETCH(QString, type);
    QFETCH(QString, key);
    QFETCH(bool, with_record);

    const auto make = [&](const QString &alt1, const QString &alt2) {
        const QJsonObject media {
            { "$type", type },
            { key,
              QJsonArray { QJsonObject { { "alt", alt1 }, { "image", "blob1" } },
                           QJsonObject { { "alt", alt2 }, { "image", "blob2" } } } }
        };
        QJsonObject record = makeRecordJson("a");
        record.insert("embed",
                      with_record ? QJsonObject { { "$type", "app.bsky.embed.recordWithMedia" },
                                                  { "record", QJsonObject { { "uri", "x" } } },
                                                  { "media", media } }
                                  : media);
        return record;
    };
    QCOMPARE(PostEdit::imageAlts(make("1", "2")),
             QStringList() << "1"
                           << "2");
    const PostEdit::EditedRecord edited =
            PostEdit::makeRecord(make("1", "2"), "a", QStringList() << "ja",
                                 QStringList() << "1"
                                               << "3");
    QCOMPARE(edited.error_code, QString());
    QCOMPARE(edited.record, make("1", "3"));
}

void postedit_test::test_load_changed()
{
    m_server.reset(makeRecordJson("old"));
    PostEditOperator ope;
    ope.setAccount(m_uuid);
    QSignalSpy spy(&ope, &PostEditOperator::errorOccurred);
    ope.load(URI, "other-cid", timeText(0));
    QVERIFY(spy.wait());
    QCOMPARE(spy.first().first().toString(), PostEdit::ERROR_CHANGED);
    QVERIFY(!ope.loaded());
    QVERIFY(!ope.running());
}

void postedit_test::test_save_data()
{
    typedef EditServer::PutAction Action;
    QTest::addColumn<QList<int>>("actions");
    QTest::addColumn<int>("apply_after");
    QTest::addColumn<int>("apply_after_put");
    QTest::addColumn<QString>("app_view"); // 空: 正常, fail: 取得失敗, deleted: ポストがない
    QTest::addColumn<bool>("fail_verify"); // 保存後のgetRecordが失敗する
    QTest::addColumn<QString>("error_code");
    QTest::addColumn<QString>("puts"); // 書き込んだ内容(N: 編集後, O: 元のレコード)
    QTest::addColumn<QString>("pds_text");

    const int write = static_cast<int>(Action::Write);
    const int invalid_swap = static_cast<int>(Action::InvalidSwap);
    const int write_and_fail = static_cast<int>(Action::WriteAndFail);
    const int fail_only = static_cast<int>(Action::FailOnly);
    const int other = static_cast<int>(Action::WriteOtherAndFail);
    const QList<int> normal;

    QTest::newRow("applied") << normal << 3 << -1 << "" << false << ""
                             << "N"
                             << "new";
    QTest::newRow("applied at last") << normal << 15 << -1 << "" << false << ""
                                     << "N"
                                     << "new";
    QTest::newRow("not accepted") << normal << -1 << -1 << "" << false
                                  << PostEdit::ERROR_NOT_ACCEPTED << "NO"
                                  << "old";
    QTest::newRow("applied while restoring") << normal << -1 << 2 << "" << false << ""
                                             << "NON"
                                             << "new";
    QTest::newRow("applied after restoring") << normal << 17 << -1 << "" << false << ""
                                             << "NON"
                                             << "new";
    QTest::newRow("restore failed") << (QList<int>() << write << fail_only) << -1 << -1 << ""
                                    << false << PostEdit::ERROR_UNCONFIRMED << "NO"
                                    << "new";
    QTest::newRow("rewrite failed") << (QList<int>() << write << write << fail_only) << -1 << 2
                                    << "" << false << PostEdit::ERROR_UNCONFIRMED << "NON"
                                    << "old";
    QTest::newRow("never fetched")
            << normal << -1 << -1 << "fail" << false << PostEdit::ERROR_UNCONFIRMED << "N"
            << "new";
    QTest::newRow("deleted") << normal << -1 << -1 << "deleted" << false
                             << PostEdit::ERROR_UNCONFIRMED << "N"
                             << "new";
    QTest::newRow("invalid swap") << (QList<int>() << invalid_swap) << -1 << -1 << "" << false
                                  << PostEdit::ERROR_CHANGED << "N"
                                  << "old";
    QTest::newRow("written without response")
            << (QList<int>() << write_and_fail) << 1 << -1 << "" << false << ""
            << "N"
            << "new";
    QTest::newRow("not written without response")
            << (QList<int>() << fail_only) << -1 << -1 << "" << false << "InternalServerError"
            << "N"
            << "old";
    QTest::newRow("written by other")
            << (QList<int>() << other) << -1 << -1 << "" << false << PostEdit::ERROR_CHANGED << "N"
            << "other";
    QTest::newRow("unknown result") << (QList<int>() << write_and_fail) << -1 << -1 << "" << true
                                    << PostEdit::ERROR_UNCONFIRMED << "N"
                                    << "new";
}

void postedit_test::test_save()
{
    QFETCH(QList<int>, actions);
    QFETCH(int, apply_after);
    QFETCH(int, apply_after_put);
    QFETCH(QString, app_view);
    QFETCH(bool, fail_verify);
    QFETCH(QString, error_code);
    QFETCH(QString, puts);
    QFETCH(QString, pds_text);

    const QJsonObject original = makeRecordJson("old");
    const QJsonObject edited = makeRecordJson("new");
    m_server.reset(original);
    for (const int action : actions) {
        m_server.put_actions.append(static_cast<EditServer::PutAction>(action));
    }
    m_server.apply_after = apply_after;
    m_server.apply_after_put = apply_after_put;
    m_server.fail_get_posts = (app_view == "fail");
    m_server.post_deleted = (app_view == "deleted");
    m_server.fail_get_record_from = fail_verify ? 2 : -1;

    // 再編集の禁止はアプリを終了するまで残るので、ポストを分ける
    const QString uri = URI + QString(QTest::currentDataTag()).remove(' ');
    PostEditOperator ope;
    ope.setAccount(m_uuid);
    ope.setConfirmInterval(1);
    ope.load(uri, makeCid(original), timeText(-60));
    QTRY_VERIFY(ope.loaded() && !ope.running());
    QCOMPARE(ope.text(), QString("old"));
    QVERIFY(!ope.isChanged("old", ope.languages(), ope.alts()));
    QVERIFY(ope.isChanged("new", ope.languages(), ope.alts()));

    QSignalSpy spy(&ope, &PostEditOperator::finished);
    QSignalSpy spy_error(&ope, &PostEditOperator::errorOccurred);
    ope.save("new", ope.languages(), ope.alts());
    QVERIFY(ope.running());
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 10 * 1000);
    QVERIFY(!ope.running());
    QCOMPARE(spy.first().first().toBool(), error_code.isEmpty());
    QCOMPARE(spy_error.count(), error_code.isEmpty() ? 0 : 1);
    if (!error_code.isEmpty()) {
        QCOMPARE(spy_error.first().first().toString(), error_code);
    }

    QCOMPARE(m_server.puts.count(), puts.length());
    for (int i = 0; i < puts.length(); i++) {
        const bool is_new = puts.at(i) == 'N';
        QCOMPARE(m_server.puts.at(i).record, is_new ? edited : original);
        QCOMPARE(m_server.puts.at(i).swap_cid, makeCid(is_new ? original : edited));
    }
    QCOMPARE(m_server.record.value("text").toString(), pds_text);
    QCOMPARE(PostEdit::isUnconfirmed(uri), error_code == PostEdit::ERROR_UNCONFIRMED);
}

void postedit_test::test_save_expired()
{
    const QJsonObject original = makeRecordJson("old");
    m_server.reset(original);
    PostEditOperator ope;
    ope.setAccount(m_uuid);
    ope.load(URI, makeCid(original), timeText(-290));
    QTRY_VERIFY(ope.loaded() && !ope.running());
    QSignalSpy spy_error(&ope, &PostEditOperator::errorOccurred);
    ope.save("new", ope.languages(), ope.alts());
    QCOMPARE(spy_error.count(), 1);
    QCOMPARE(spy_error.first().first().toString(), PostEdit::ERROR_EXPIRED);
    QCOMPARE(m_server.puts.count(), 0);
}

void postedit_test::test_replacePost()
{
    const QString time = timeText(-3600);
    const auto feed = [&](const QJsonObject &target) {
        return QJsonArray {
            QJsonObject { { "post", makePostView(URI + "a", "a", "text a", time) } },
            QJsonObject { { "post", target } },
            QJsonObject { { "post", makePostView(URI + "c", "c", "text c", time) } },
        };
    };
    const QJsonObject before = makePostView(URI, "old", "before", time);
    const QJsonObject after = makePostView(URI, "new", "after", time, timeText(-3500));

    TimelineListModel model;
    model.setAccount(m_uuid);
    model.setDisplayInterval(0);
    const auto verify = [&](const QString &cid, const QString &text) {
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), QString("a"));
        QCOMPARE(model.item(1, TimelineListModel::CidRole).toString(), cid);
        QCOMPARE(model.item(1, TimelineListModel::RecordTextPlainRole).toString(), text);
        QCOMPARE(model.item(2, TimelineListModel::CidRole).toString(), QString("c"));
    };

    m_server.timeline = feed(before);
    getLatest(model);
    verify("old", "before");

    QSignalSpy spy(&model, &TimelineListModel::dataChanged);
    m_server.timeline = feed(after);
    getLatest(model);
    verify("new", "after");
    QVERIFY(std::any_of(spy.constBegin(), spy.constEnd(), [](const QList<QVariant> &args) {
        return args.first().toModelIndex().row() == 1;
    }));

    // 取り込みの遅れた応答で編集前に戻さない
    m_server.timeline = feed(before);
    getLatest(model);
    verify("new", "after");
}

void postedit_test::test_replacePost_repost()
{
    const QString time = timeText(-3600);
    m_server.timeline = QJsonArray {
        QJsonObject { { "post", makePostView(URI + "a", "a", "text a", time) } },
        QJsonObject { { "post", makePostView(URI, "old", "before", time) } },
    };
    TimelineListModel model;
    model.setAccount(m_uuid);
    model.setDisplayInterval(0);
    getLatest(model);
    QCOMPARE(model.rowCount(), 2);

    // リポストされたポストは従来どおり先頭へ移動する
    m_server.timeline = QJsonArray { QJsonObject {
            { "post", makePostView(URI, "new", "after", time, timeText(-3500)) },
            { "reason",
              QJsonObject { { "$type", "app.bsky.feed.defs#reasonRepost" },
                            { "by",
                              QJsonObject { { "did", "did:plc:other" },
                                            { "handle", "other.bsky.social" } } },
                            { "indexedAt", timeText(60) } } } } };
    getLatest(model);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), QString("new"));
    QCOMPARE(model.item(0, TimelineListModel::RecordTextPlainRole).toString(), QString("after"));
    QCOMPARE(model.item(1, TimelineListModel::CidRole).toString(), QString("a"));
}

void postedit_test::test_reloadPost()
{
    const QString time = timeText(-60);
    m_server.timeline = QJsonArray {
        QJsonObject { { "post", makePostView(URI + "a", "a", "text a", time) } },
        QJsonObject { { "post", makePostView(URI, "old", "before", time) } },
    };
    TimelineListModel model;
    model.setAccount(m_uuid);
    model.setDisplayInterval(0);
    getLatest(model);
    QVERIFY(model.canEditPost(1));
    const QVariantMap source = model.editPostSource(1);
    QCOMPARE(source.value("uri").toString(), URI);
    QCOMPARE(source.value("cid").toString(), QString("old"));
    QCOMPARE(source.value("indexedAt").toString(), time);

    m_server.posts = QJsonArray { makePostView(URI, "new", "after", time, timeText(0)) };
    model.reloadPost(URI);
    QTRY_COMPARE(model.item(1, TimelineListModel::CidRole).toString(), QString("new"));
    QCOMPARE(model.item(1, TimelineListModel::RecordTextPlainRole).toString(), QString("after"));
    QCOMPARE(model.item(1, TimelineListModel::IsEditedRole).toBool(), true);
    QCOMPARE(model.rowCount(), 2);
    QVERIFY(!model.canEditPost(1));
    m_server.posts = QJsonArray();
}

void postedit_test::test_canEditPost_data()
{
    QTest::addColumn<QJsonObject>("post");
    QTest::addColumn<bool>("editable");

    const auto withLink = [](const QString &url) {
        QJsonObject post = makePostView(URI, "x", "text", timeText(-60));
        post.insert("embed",
                    QJsonObject { { "$type", "app.bsky.embed.external#view" },
                                  { "external",
                                    QJsonObject { { "uri", url },
                                                  { "title", "t" },
                                                  { "description", "d" } } } });
        return post;
    };
    QJsonObject long_post = makePostView(URI, "x", "text", timeText(-60));
    QJsonObject long_record = long_post.value("record").toObject();
    long_record.insert("site.mochott.longPost",
                       QJsonObject { { "uri", "at://did:plc:editor/site.mochott.article/l1" },
                                     { "cid", "long-cid" } });
    long_post.insert("record", long_record);

    QTest::newRow("editable") << makePostView(URI, "x", "text", timeText(-60)) << true;
    QTest::newRow("link") << withLink("https://example.com/") << true;
    QTest::newRow("other user") << makePostView("at://did:plc:other/app.bsky.feed.post/p1", "x",
                                                "text", timeText(-60))
                                << false;
    QTest::newRow("edited") << makePostView(URI, "x", "text", timeText(-60), timeText(-30))
                            << false;
    QTest::newRow("expired") << makePostView(URI, "x", "text", timeText(-286)) << false;
    QTest::newRow("poll") << withLink("https://poll.tokimeki.tech/p/did:plc:editor/poll1") << false;
    QTest::newRow("long post") << long_post << false;
}

void postedit_test::test_canEditPost()
{
    QFETCH(QJsonObject, post);
    QFETCH(bool, editable);

    m_server.timeline = QJsonArray { QJsonObject { { "post", post } } };
    TimelineListModel model;
    model.setAccount(m_uuid);
    model.setDisplayInterval(0);
    getLatest(model);
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.canEditPost(0), editable);
    QCOMPARE(model.canEditPost(1), false);
    QCOMPARE(model.canEditPost(-1), false);
}

void postedit_test::test_anyFeed()
{
    // レコードは編集前のcidを参照している
    const QString time = timeText(-3600);
    m_server.records = QJsonArray { QJsonObject {
            { "uri", "at://did:plc:editor/app.bsky.feed.repost/r1" },
            { "cid", "repost-cid" },
            { "value",
              QJsonObject { { "$type", "app.bsky.feed.repost" },
                            { "createdAt", time },
                            { "subject", QJsonObject { { "uri", URI }, { "cid", "old" } } } } } } };
    m_server.posts = QJsonArray { makePostView(URI, "new", "after", time, timeText(-3500)) };

    AnyFeedListModel model;
    model.setAccount(m_uuid);
    model.setTargetDid(DID);
    model.setTargetServiceEndpoint(AccountManager::getInstance()->getAccount(m_uuid).service);
    model.setFeedType(AnyFeedListModel::RepostFeedType);
    for (int i = 0; i < 2; i++) {
        // 2回目の取得でも編集前のcidの行を追加しない
        getLatest(model);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.item(0, TimelineListModel::CidRole).toString(), QString("new"));
        QCOMPARE(model.item(0, TimelineListModel::RecordTextPlainRole).toString(),
                 QString("after"));
        QCOMPARE(model.item(0, TimelineListModel::IsRepostedByRole).toBool(), true);
    }
    m_server.posts = QJsonArray();
}

QTEST_MAIN(postedit_test)

#include "tst_postedit_test.moc"
