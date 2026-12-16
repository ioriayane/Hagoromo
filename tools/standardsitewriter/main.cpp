#include "blogclient.h"
#include "blogcommands.h"
#include "sessionstore.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QLoggingCategory>
#include <QTextStream>

#include <iostream>
#include <string>

#ifdef Q_OS_WIN
#    include <windows.h>
#else
#    include <termios.h>
#    include <unistd.h>
#endif

namespace {

// 入力を画面に表示しないようにしてパスワードを読む
QString readPassword(QTextStream &err)
{
    err << "App password: " << Qt::flush;
    std::string line;
#ifdef Q_OS_WIN
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    const bool console = GetConsoleMode(input, &mode);
    if (console)
        SetConsoleMode(input, mode & ~ENABLE_ECHO_INPUT);
    std::getline(std::cin, line);
    if (console)
        SetConsoleMode(input, mode);
#else
    termios old_attr;
    const bool terminal = isatty(STDIN_FILENO) && (tcgetattr(STDIN_FILENO, &old_attr) == 0);
    if (terminal) {
        termios new_attr = old_attr;
        new_attr.c_lflag &= ~ECHO;
        tcsetattr(STDIN_FILENO, TCSANOW, &new_attr);
    }
    std::getline(std::cin, line);
    if (terminal)
        tcsetattr(STDIN_FILENO, TCSANOW, &old_attr);
#endif
    err << Qt::endl;
    QString password = QString::fromStdString(line).trimmed();
    line.assign(line.size(), '\0');
    return password;
}

bool readTextFile(const QString &path, QString &text)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    text = QString::fromUtf8(file.readAll());
    return true;
}

QStringList splitTags(const QString &text)
{
    QStringList tags;
    for (const auto &tag : text.split(",")) {
        if (!tag.trimmed().isEmpty())
            tags.append(tag.trimmed());
    }
    return tags;
}

}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("relog"));
    QCoreApplication::setApplicationName(QStringLiteral("StandardSiteWriter"));

    QTextStream out(stdout);
    QTextStream err(stderr);

    QCommandLineParser parser;
    parser.setApplicationDescription(
            "Test blog writer for Standard.site.\n"
            "\n"
            "Commands:\n"
            "  login --handle <handle> [--service <url>]\n"
            "  logout\n"
            "  blog create --name <name> --url <https url> [--description <text>] [--icon "
            "<image>]\n"
            "  blog list\n"
            "  blog delete <rkey>\n"
            "  entry create --title <title> [--text <file> | --body <text>] [--path <path>]\n"
            "               [--draft] [--published-at now|+1h|-2d|ISO] [--updated-at ...]\n"
            "               [--tags a,b] [--cover <image>] [--count <n>] [--blog <rkey|at-uri>]\n"
            "               [--site <at-uri|https url>] [--no-text-content] [--document-only]\n"
            "  entry publish <rkey> [--published-at ...]\n"
            "  entry update <rkey> [--title ...] [--text ...|--body ...] [--path ...] [--tags "
            "...]\n"
            "               [--cover ...] [--published-at ...] [--updated-at ...]\n"
            "  entry delete <rkey>\n"
            "  list\n"
            "  subscribe <publication at-uri>\n"
            "  unsubscribe <publication at-uri>\n"
            "  clean [--all-documents]\n"
            "  export --out <dir> [--blog <rkey|at-uri>]");
    parser.addHelpOption();
    parser.addPositionalArgument("command", "Command to run.");

    const QCommandLineOption account_option(
            "account", "Name of the saved session to use (default: default).", "name", "default");
    const QCommandLineOption handle_option("handle", "Handle or DID to log in.", "handle");
    const QCommandLineOption service_option("service", "Service to log in.", "url",
                                            "https://bsky.social");
    const QCommandLineOption name_option("name", "Name of the publication.", "name");
    const QCommandLineOption url_option("url", "URL of the publication.", "url");
    const QCommandLineOption description_option("description", "Description of the publication.",
                                                "text");
    const QCommandLineOption icon_option("icon", "Icon image of the publication.", "file");
    const QCommandLineOption title_option("title", "Title of the entry.", "title");
    const QCommandLineOption text_option("text", "Markdown file of the body.", "file");
    const QCommandLineOption body_option("body", "Body of the entry.", "text");
    const QCommandLineOption path_option("path", "Path of the entry page.", "path");
    const QCommandLineOption draft_option("draft", "Create as a draft (no document).");
    const QCommandLineOption published_at_option("published-at", "Published date and time.",
                                                 "time");
    const QCommandLineOption updated_at_option("updated-at", "Updated date and time.", "time");
    const QCommandLineOption tags_option("tags", "Comma separated tags.", "tags");
    const QCommandLineOption cover_option("cover", "Cover image of the entry.", "file");
    const QCommandLineOption count_option("count", "Number of entries to create.", "n", "1");
    const QCommandLineOption blog_option("blog", "Publication of the entry.", "rkey|at-uri");
    const QCommandLineOption site_option("site", "Replace the site of the document.", "value");
    const QCommandLineOption no_text_content_option("no-text-content",
                                                    "Create the document without textContent.");
    const QCommandLineOption document_only_option("document-only",
                                                  "Create only the document without the entry.");
    const QCommandLineOption all_documents_option(
            "all-documents", "Delete all documents including ones of other services.");
    const QCommandLineOption out_option("out", "Output folder.", "dir");
    const QCommandLineOption verbose_option("verbose", "Show the logs of the communication.");
    parser.addOptions(
            { account_option,       handle_option,        service_option, name_option,
              url_option,           description_option,   icon_option,    title_option,
              text_option,          body_option,          path_option,    draft_option,
              published_at_option,  updated_at_option,    tags_option,    cover_option,
              count_option,         blog_option,          site_option,    no_text_content_option,
              document_only_option, all_documents_option, out_option,     verbose_option });
    parser.process(app);

    if (!parser.isSet(verbose_option)) {
        // 通信の詳細なログは出さない(結果とエラーはコマンドから出力する)
        QLoggingCategory::setFilterRules(QStringLiteral("*.debug=false\n*.info=false\n"
                                                        "*.warning=false\n*.critical=false"));
    }

    const QStringList args = parser.positionalArguments();
    if (args.isEmpty()) {
        parser.showHelp(1);
    }
    const QString command = args.at(0);
    const QString sub_command = args.value(1);
    const QString target = args.value(2);

    const QString account = parser.value(account_option);
    if (!SessionStore::isValidAccountName(account)) {
        err << "Invalid account name: " << account << Qt::endl;
        return 1;
    }
    SessionStore store;
    BlogClient client(store, account);
    BlogCommands commands(client, out);

    EntryOptions entry_options;
    entry_options.blog = parser.value(blog_option);
    entry_options.title = parser.value(title_option);
    if (parser.isSet(text_option)) {
        if (!readTextFile(parser.value(text_option), entry_options.content)) {
            err << "Failed to read: " << parser.value(text_option) << Qt::endl;
            return 1;
        }
        entry_options.hasContent = true;
    } else if (parser.isSet(body_option)) {
        entry_options.content = parser.value(body_option);
        entry_options.hasContent = true;
    }
    entry_options.path = parser.value(path_option);
    entry_options.draft = parser.isSet(draft_option);
    entry_options.publishedAt = parser.value(published_at_option);
    entry_options.updatedAt = parser.value(updated_at_option);
    entry_options.hasTags = parser.isSet(tags_option);
    entry_options.tags = splitTags(parser.value(tags_option));
    entry_options.coverPath = parser.value(cover_option);
    bool count_ok = false;
    entry_options.count = parser.value(count_option).toInt(&count_ok);
    if (!count_ok) {
        err << "Invalid --count: " << parser.value(count_option) << Qt::endl;
        return 1;
    }
    entry_options.site = parser.value(site_option);
    entry_options.withoutTextContent = parser.isSet(no_text_content_option);
    entry_options.documentOnly = parser.isSet(document_only_option);

    bool success = false;
    bool known = true;
    if (command == "login") {
        const QString handle = parser.value(handle_option);
        if (handle.isEmpty()) {
            err << "--handle is required." << Qt::endl;
            return 1;
        }
        const QString password = readPassword(err);
        if (password.isEmpty()) {
            err << "The app password is empty." << Qt::endl;
            return 1;
        }
        success = client.login(parser.value(service_option), handle, password);
        if (success) {
            out << "Logged in: " << client.session().handle << " (" << client.session().did << ") "
                << client.session().service << Qt::endl;
            out << "Session: " << store.filePath(account) << Qt::endl;
        } else {
            err << client.errorMessage() << Qt::endl;
            return 1;
        }
        return 0;
    } else if (command == "logout") {
        if (!store.remove(account)) {
            err << "Failed to remove: " << store.filePath(account) << Qt::endl;
            return 1;
        }
        out << "Logged out: " << account << Qt::endl;
        return 0;
    } else if (command == "blog") {
        if (sub_command == "create") {
            success = commands.createBlog(parser.value(name_option), parser.value(url_option),
                                          parser.value(description_option),
                                          parser.value(icon_option));
        } else if (sub_command == "list") {
            success = commands.listBlogs();
        } else if (sub_command == "delete") {
            success = commands.deleteBlog(target);
        } else {
            known = false;
        }
    } else if (command == "entry") {
        if (sub_command == "create") {
            success = commands.createEntries(entry_options);
        } else if (sub_command == "publish") {
            success = commands.publishEntry(target, entry_options);
        } else if (sub_command == "update") {
            success = commands.updateEntry(target, entry_options);
        } else if (sub_command == "delete") {
            success = commands.deleteEntry(target);
        } else {
            known = false;
        }
    } else if (command == "list") {
        success = commands.listEntries();
    } else if (command == "subscribe") {
        success = commands.subscribe(sub_command);
    } else if (command == "unsubscribe") {
        success = commands.unsubscribe(sub_command);
    } else if (command == "clean") {
        success = commands.clean(parser.isSet(all_documents_option));
    } else if (command == "export") {
        success = commands.exportFiles(parser.value(out_option), parser.value(blog_option));
    } else {
        known = false;
    }

    if (!known) {
        err << "Unknown command: " << args.join(" ") << Qt::endl << Qt::endl;
        parser.showHelp(1);
    }
    if (!success) {
        err << commands.errorMessage() << Qt::endl;
        return 1;
    }
    return 0;
}
