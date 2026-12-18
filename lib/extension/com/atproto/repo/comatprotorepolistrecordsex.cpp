#include "comatprotorepolistrecordsex.h"

namespace AtProtocolInterface {

ComAtprotoRepoListRecordsEx::ComAtprotoRepoListRecordsEx(QObject *parent)
    : ComAtprotoRepoListRecords { parent }
{
}

void ComAtprotoRepoListRecordsEx::listLikes(const QString &repo, const QString &cursor)
{
    listRecords(repo, "app.bsky.feed.like", 50, cursor, false);
}

void ComAtprotoRepoListRecordsEx::listReposts(const QString &repo, const QString &cursor)
{
    listRecords(repo, "app.bsky.feed.repost", 50, cursor, false);
}

void ComAtprotoRepoListRecordsEx::listListItems(const QString &repo, const QString &cursor)
{
    listRecords(repo, "app.bsky.graph.listitem", 100, cursor, false);
}

void ComAtprotoRepoListRecordsEx::listWhiteWindItems(const QString &repo, const QString &cursor)
{
    listRecords(repo, "com.whtwnd.blog.entry", 10, cursor, false);
}

void ComAtprotoRepoListRecordsEx::listLinkatItems(const QString &repo, const QString &cursor)
{
    Q_UNUSED(cursor)
    listRecords(repo, "blue.linkat.board", 1, QString(), false);
}

void ComAtprotoRepoListRecordsEx::listProfileLinks(const QString &repo, const QString &cursor)
{
    listRecords(repo, "app.bsky.actor.link", 100, cursor, false);
}

void ComAtprotoRepoListRecordsEx::listStandardDocuments(const QString &repo, const QString &cursor,
                                                        int limit)
{
    listRecords(repo, "site.standard.document", limit, cursor, false);
}

void ComAtprotoRepoListRecordsEx::listStandardSubscriptions(const QString &repo,
                                                            const QString &cursor)
{
    listRecords(repo, "site.standard.graph.subscription", 100, cursor, false);
}

bool ComAtprotoRepoListRecordsEx::parseJson(bool success, const QString reply_json)
{
    success = ComAtprotoRepoListRecords::parseJson(success, reply_json);

    return success;
}

}
