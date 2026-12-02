#include "backend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
#include <filesystem>
#include <memory>

namespace lemonyde {

namespace {

namespace fs = std::filesystem;

struct CommandResult {
    int exitCode = -1;
    QString output;
};

QString fromPath(const fs::path& path) {
    return QString::fromStdString(path.string());
}

fs::path toPath(const QString& path) {
    return fs::path(path.toStdString());
}

CommandResult runCapture(const QString& program, const QStringList& args, int timeoutMs = 5000) {
    QProcess process;
    process.setProgram(program);
    process.setArguments(args);
    process.start();
    if (!process.waitForStarted(2000)) {
        return {-1, {}};
    }
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(500);
        return {-1, QString::fromLocal8Bit(process.readAllStandardOutput()) +
                        QString::fromLocal8Bit(process.readAllStandardError())};
    }
    const QString output = QString::fromLocal8Bit(process.readAllStandardOutput()) +
                           QString::fromLocal8Bit(process.readAllStandardError());
    const int code = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    return {code, output};
}

bool isNightcapNativeInstalled() {
    if (which(QStringLiteral("pacman"))) {
        return runCapture(QStringLiteral("pacman"), {QStringLiteral("-Q"), QStringLiteral("nightcap")}, 3000).exitCode == 0;
    }
    if (which(QStringLiteral("rpm"))) {
        return runCapture(QStringLiteral("rpm"), {QStringLiteral("-q"), QStringLiteral("nightcap")}, 3000).exitCode == 0;
    }
    if (which(QStringLiteral("dpkg"))) {
        return runCapture(QStringLiteral("dpkg"), {QStringLiteral("-l"), QStringLiteral("nightcap")}, 3000).exitCode == 0;
    }
    return false;
}

QStringList splitLines(const QString& text) {
    QStringList lines = text.split(QLatin1Char('\n'));
    if (!lines.isEmpty() && lines.last().isEmpty()) {
        lines.removeLast();
    }
    return lines;
}

struct YamlKey {
    bool ok = false;
    int indent = 0;
    QString key;
    QString rest;
};

YamlKey yamlLineKey(const QString& line) {
    const QString trimmed = line.trimmed();
    if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#'))) {
        return {};
    }
    int indent = 0;
    while (indent < line.size() && line.at(indent).isSpace()) {
        ++indent;
    }
    const int colon = trimmed.indexOf(QLatin1Char(':'));
    if (colon < 0) {
        return {};
    }
    const QString key = trimmed.left(colon).trimmed();
    if (key.isEmpty() || key.contains(QLatin1Char(' ')) || key.startsWith(QLatin1Char('-'))) {
        return {};
    }
    return {true, indent, key, trimmed.mid(colon + 1).trimmed()};
}

QString yamlScalar(const QString& raw) {
    QString value = raw;
    const int comment = value.indexOf(QLatin1Char('#'));
    if (comment == 0 || (comment > 0 && value.at(comment - 1) == QLatin1Char(' '))) {
        value = value.left(comment);
    }
    value = value.trimmed();
    while (value.size() >= 2 &&
           ((value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"'))) ||
            (value.startsWith(QLatin1Char('\'')) && value.endsWith(QLatin1Char('\''))))) {
        value = value.mid(1, value.size() - 2);
    }
    return value;
}

int yamlLocate(const QStringList& lines, const QStringList& keys) {
    int start = 0;
    int end = lines.size();
    int parentIndent = -1;
    bool hasParent = false;

    for (int keyIndex = 0; keyIndex < keys.size(); ++keyIndex) {
        int hit = -1;
        int indent = -1;
        QString rest;

        for (int i = start; i < end; ++i) {
            const YamlKey entry = yamlLineKey(lines.at(i));
            if (!entry.ok) {
                continue;
            }
            if (hasParent && entry.indent <= parentIndent) {
                break;
            }
            if (entry.key == keys.at(keyIndex)) {
                hit = i;
                indent = entry.indent;
                rest = entry.rest;
                break;
            }
        }

        if (hit < 0) {
            return -1;
        }
        if (keyIndex + 1 == keys.size()) {
            return hit;
        }
        if (!yamlScalar(rest).isEmpty()) {
            return -1;
        }

        hasParent = true;
        parentIndent = indent;
        start = hit + 1;
        int j = start;
        while (j < end) {
            const YamlKey entry = yamlLineKey(lines.at(j));
            if (entry.ok && entry.indent <= indent) {
                break;
            }
            ++j;
        }
        end = j;
    }
    return -1;
}

QString spaces(int count) {
    return QString(count, QLatin1Char(' '));
}

bool copyTreeHardlinks(const fs::path& source, const fs::path& destination, QString* error) {
    std::error_code ec;
    const fs::file_status status = fs::symlink_status(source, ec);
    if (ec) {
        if (error) {
            *error = QString::fromStdString(ec.message());
        }
        return false;
    }

    if (fs::is_symlink(status)) {
        const fs::path target = fs::read_symlink(source, ec);
        if (ec) {
            if (error) {
                *error = QString::fromStdString(ec.message());
            }
            return false;
        }
        fs::remove(destination, ec);
        ec.clear();
        fs::create_symlink(target, destination, ec);
        if (ec && error) {
            *error = QString::fromStdString(ec.message());
        }
        return !ec;
    }

    if (fs::is_directory(status)) {
        fs::create_directories(destination, ec);
        if (ec) {
            if (error) {
                *error = QString::fromStdString(ec.message());
            }
            return false;
        }
        fs::directory_iterator it(source, ec);
        const fs::directory_iterator end;
        if (ec) {
            if (error) {
                *error = QString::fromStdString(ec.message());
            }
            return false;
        }
        for (; it != end; it.increment(ec)) {
            if (ec) {
                break;
            }
            if (!copyTreeHardlinks(it->path(), destination / it->path().filename(), error)) {
                return false;
            }
        }
        if (ec && error) {
            *error = QString::fromStdString(ec.message());
        }
        return !ec;
    }

    fs::remove(destination, ec);
    ec.clear();
    fs::create_hard_link(source, destination, ec);
    if (ec) {
        ec.clear();
        fs::copy_file(source, destination, fs::copy_options::overwrite_existing, ec);
    }
    if (ec && error) {
        *error = QString::fromStdString(ec.message());
    }
    return !ec;
}

void seedSlot(const QString& home, RuntimeFlavor flavor) {
    const AppPaths main = AppPaths::forFlavor(flavor);
    const fs::path slotData = toPath(home + QStringLiteral("/.local/share/mocktail"));

    if (!fs::exists(slotData) && fs::is_directory(toPath(main.dataDir))) {
        for (const QString& item : {QStringLiteral("payloads"), QStringLiteral("rbx_bin"), QStringLiteral("current.json")}) {
            const fs::path source = toPath(main.dataDir) / toPath(item);
            if (fs::exists(source)) {
                copyTreeHardlinks(source, slotData / toPath(item), nullptr);
            }
        }
    }

    const QString slotConfig = home + QStringLiteral("/.config/mocktail");
    QDir().mkpath(slotConfig);
    for (const QString& file : {QStringLiteral("fflags.json"), QStringLiteral("config.yaml")}) {
        const QString destination = slotConfig + QLatin1Char('/') + file;
        if (!QFileInfo::exists(destination)) {
            QFile::copy(main.configDir + QLatin1Char('/') + file, destination);
        }
    }
}

bool prepareNativeLauncher(const QString& home, QString* error) {
    const fs::path executable = toPath(findExecutable(QStringLiteral("mocktail")));
    std::error_code ec;
    const fs::path realExecutable = fs::canonical(executable, ec);
    if (ec || realExecutable.empty()) {
        if (error) {
            *error = QStringLiteral("couldn't find `mocktail` on PATH");
        }
        return false;
    }

    const fs::path binDir = toPath(home + QStringLiteral("/bin"));
    const fs::path libDir = toPath(home + QStringLiteral("/lib"));
    fs::create_directories(binDir, ec);
    fs::create_directories(libDir, ec);

    const fs::path slotExecutable = binDir / "mocktail";
    const auto sourceSize = fs::file_size(realExecutable, ec);
    const auto sourceTime = fs::last_write_time(realExecutable, ec);
    bool stale = true;
    if (fs::exists(slotExecutable)) {
        std::error_code local;
        const auto slotSize = fs::file_size(slotExecutable, local);
        const auto slotTime = fs::last_write_time(slotExecutable, local);
        stale = local || sourceSize != slotSize || slotTime < sourceTime;
    }

    if (stale) {
        fs::remove(slotExecutable, ec);
        ec.clear();
        fs::create_hard_link(realExecutable, slotExecutable, ec);
        if (ec) {
            ec.clear();
            fs::copy_file(realExecutable, slotExecutable, fs::copy_options::overwrite_existing, ec);
        }
        if (ec) {
            if (error) {
                *error = QString::fromStdString(ec.message());
            }
            return false;
        }
        fs::permissions(slotExecutable,
                        fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
                        fs::perm_options::add, ec);
    }

    fs::path realLibrary = realExecutable.parent_path().parent_path() / "lib/mocktail";
    if (!fs::is_directory(realLibrary)) {
        realLibrary = "/usr/lib/mocktail";
    }
    if (fs::is_directory(realLibrary)) {
        const fs::path link = libDir / "mocktail";
        fs::remove(link, ec);
        ec.clear();
        fs::create_symlink(realLibrary, link, ec);
        if (ec) {
            if (error) {
                *error = QString::fromStdString(ec.message());
            }
            return false;
        }

        fs::directory_iterator it(realLibrary, ec);
        const fs::directory_iterator end;
        if (!ec) {
            for (; it != end; it.increment(ec)) {
                if (ec) {
                    break;
                }
                const QString fileName = fromPath(it->path().filename());
                if (!fileName.contains(QStringLiteral(".so"))) {
                    continue;
                }
                const fs::path destination = binDir / it->path().filename();
                fs::remove(destination, ec);
                ec.clear();
                fs::create_symlink(it->path(), destination, ec);
                if (ec) {
                    break;
                }
            }
        }
    }

    if (ec) {
        if (error) {
            *error = QString::fromStdString(ec.message());
        }
        return false;
    }
    return true;
}

}  // namespace

AppPaths AppPaths::forFlavor(RuntimeFlavor flavor) {
    QString configDir;
    QString dataDir;
    if (isNative(flavor)) {
        configDir = xdgConfigHome() + QStringLiteral("/mocktail");
        dataDir = xdgDataHome() + QStringLiteral("/mocktail");
    } else {
        const QString base = realHome() + QStringLiteral("/.var/app/") + appId(flavor);
        configDir = base + QStringLiteral("/config/mocktail");
        dataDir = base + QStringLiteral("/data/mocktail");
    }
    return {
        configDir,
        dataDir,
        configDir + QStringLiteral("/fflags.json"),
        configDir + QStringLiteral("/config.yaml"),
        configDir + QStringLiteral("/textures"),
        configDir + QStringLiteral("/dumps"),
    };
}

QString realHome() {
    const QString home = QDir::homePath();
    return home.isEmpty() ? QStringLiteral(".") : home;
}

QString xdgDataHome() {
    const QString value = qEnvironmentVariable("XDG_DATA_HOME");
    return value.isEmpty() ? realHome() + QStringLiteral("/.local/share") : value;
}

QString xdgConfigHome() {
    const QString value = qEnvironmentVariable("XDG_CONFIG_HOME");
    return value.isEmpty() ? realHome() + QStringLiteral("/.config") : value;
}

QString xdgCacheHome() {
    const QString value = qEnvironmentVariable("XDG_CACHE_HOME");
    return value.isEmpty() ? realHome() + QStringLiteral("/.cache") : value;
}

QString instancesDir() {
    return xdgDataHome() + QStringLiteral("/lemonyde/instances");
}

QString slotHome(int slot) {
    return instancesDir() + QStringLiteral("/slot-%1").arg(slot);
}

RuntimeFlavor detectRuntimeFlavor() {
    if (which(QStringLiteral("flatpak"))) {
        if (runCapture(QStringLiteral("flatpak"), {QStringLiteral("info"), QString::fromLatin1(kNightcapAppId)}, 4000).exitCode == 0) {
            return RuntimeFlavor::NightcapFlatpak;
        }
        if (runCapture(QStringLiteral("flatpak"), {QStringLiteral("info"), QString::fromLatin1(kMocktailAppId)}, 4000).exitCode == 0) {
            return RuntimeFlavor::MocktailFlatpak;
        }
    }
    if (which(QStringLiteral("mocktail"))) {
        return isNightcapNativeInstalled() ? RuntimeFlavor::NightcapNative : RuntimeFlavor::MocktailNative;
    }
    return RuntimeFlavor::None;
}

bool isNative(RuntimeFlavor flavor) {
    return flavor == RuntimeFlavor::MocktailNative || flavor == RuntimeFlavor::NightcapNative;
}

QString appId(RuntimeFlavor flavor) {
    return (flavor == RuntimeFlavor::NightcapFlatpak || flavor == RuntimeFlavor::NightcapNative)
               ? QString::fromLatin1(kNightcapAppId)
               : QString::fromLatin1(kMocktailAppId);
}

QString packageName(RuntimeFlavor flavor) {
    return (flavor == RuntimeFlavor::NightcapFlatpak || flavor == RuntimeFlavor::NightcapNative)
               ? QStringLiteral("nightcap")
               : QStringLiteral("mocktail");
}

QString displayName(RuntimeFlavor flavor) {
    return (flavor == RuntimeFlavor::NightcapFlatpak || flavor == RuntimeFlavor::NightcapNative)
               ? QStringLiteral("Nightcap")
               : QStringLiteral("Mocktail");
}

QString flavorVersion(RuntimeFlavor flavor) {
    if (flavor == RuntimeFlavor::MocktailFlatpak || flavor == RuntimeFlavor::NightcapFlatpak) {
        const QString output = runCapture(QStringLiteral("flatpak"),
                                          {QStringLiteral("info"), appId(flavor)}, 4000).output;
        for (const QString& line : output.split(QLatin1Char('\n'))) {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith(QStringLiteral("Version:"))) {
                return trimmed.mid(8).trimmed();
            }
        }
        return {};
    }
    if (isNative(flavor)) {
        const QString output = runCapture(QStringLiteral("mocktail"), {QStringLiteral("--version")}, 3000).output;
        for (const QString& line : output.split(QLatin1Char('\n'))) {
            const QString trimmed = line.trimmed();
            if (!trimmed.isEmpty()) {
                return trimmed;
            }
        }
    }
    return {};
}

int runningInstanceCount(RuntimeFlavor flavor) {
    if (flavor == RuntimeFlavor::MocktailFlatpak || flavor == RuntimeFlavor::NightcapFlatpak) {
        const QString output = runCapture(QStringLiteral("flatpak"),
                                          {QStringLiteral("ps"), QStringLiteral("--columns=application")}, 4000).output;
        int count = 0;
        for (const QString& line : output.split(QLatin1Char('\n'))) {
            if (line.trimmed() == appId(flavor)) {
                ++count;
            }
        }
        return count;
    }
    if (isNative(flavor)) {
        const QString output = runCapture(QStringLiteral("ps"),
                                          {QStringLiteral("-eo"), QStringLiteral("comm=")}, 3000).output;
        int count = 0;
        for (const QString& line : output.split(QLatin1Char('\n'))) {
            if (line.trimmed() == QStringLiteral("mocktail")) {
                ++count;
            }
        }
        return count;
    }
    return 0;
}

bool flatpakPresent() {
    return which(QStringLiteral("flatpak"));
}

QStringList launchArgv(RuntimeFlavor flavor, const QString& textureDumpDir) {
    if (isNative(flavor)) {
        if (!textureDumpDir.isEmpty()) {
            return {QStringLiteral("env"),
                    QStringLiteral("MOCKTAIL_TEXTURE_DUMP_DIR=") + textureDumpDir,
                    QStringLiteral("mocktail")};
        }
        return {QStringLiteral("mocktail")};
    }
    if (!textureDumpDir.isEmpty()) {
        return {QStringLiteral("flatpak"), QStringLiteral("run"),
                QStringLiteral("--env=MOCKTAIL_TEXTURE_DUMP_DIR=") + textureDumpDir,
                appId(flavor)};
    }
    return {QStringLiteral("flatpak"), QStringLiteral("run"), appId(flavor)};
}

QStringList nativePkgArgv(PkgOp op, RuntimeFlavor flavor) {
    const QString package = packageName(flavor);

    for (const QString& helper : {QStringLiteral("paru"), QStringLiteral("yay")}) {
        if (!which(helper)) {
            continue;
        }
        QStringList argv{helper};
        if (op == PkgOp::Install) {
            argv << QStringLiteral("-S") << QStringLiteral("--needed") << QStringLiteral("--noconfirm");
        } else if (op == PkgOp::Update) {
            argv << QStringLiteral("-Syu") << QStringLiteral("--noconfirm");
        } else {
            argv << QStringLiteral("-Rns");
        }
        argv << package;
        return argv;
    }

    QString root;
    for (const QString& candidate : {QStringLiteral("sudo"), QStringLiteral("doas"), QStringLiteral("sudo-rs")}) {
        if (which(candidate)) {
            root = candidate;
            break;
        }
    }
    if (root.isEmpty()) {
        return {};
    }

    QStringList argv{root};
    if (which(QStringLiteral("dnf")) || which(QStringLiteral("yum"))) {
        argv << (which(QStringLiteral("dnf")) ? QStringLiteral("dnf") : QStringLiteral("yum"));
        argv << (op == PkgOp::Install ? QStringLiteral("install")
                                     : op == PkgOp::Update ? QStringLiteral("upgrade")
                                                           : QStringLiteral("remove"));
        argv << QStringLiteral("-y") << package;
    } else if (which(QStringLiteral("pacman"))) {
        argv << QStringLiteral("pacman");
        if (op == PkgOp::Install) {
            argv << QStringLiteral("-S") << QStringLiteral("--needed") << QStringLiteral("--noconfirm") << package;
        } else if (op == PkgOp::Update) {
            argv << QStringLiteral("-Syu") << QStringLiteral("--noconfirm") << package;
        } else {
            argv << QStringLiteral("-Rns") << QStringLiteral("--noconfirm") << package;
        }
    } else if (which(QStringLiteral("zypper"))) {
        argv << QStringLiteral("zypper") << QStringLiteral("--non-interactive")
             << (op == PkgOp::Install ? QStringLiteral("install")
                                     : op == PkgOp::Update ? QStringLiteral("update")
                                                           : QStringLiteral("remove"))
             << package;
    } else if (which(QStringLiteral("apt-get"))) {
        argv << QStringLiteral("apt-get");
        if (op == PkgOp::Remove) {
            argv << QStringLiteral("remove") << QStringLiteral("-y") << package;
        } else {
            argv << QStringLiteral("install") << QStringLiteral("-y");
            if (op == PkgOp::Update) {
                argv << QStringLiteral("--only-upgrade");
            }
            argv << package;
        }
    } else if (which(QStringLiteral("apk"))) {
        argv << QStringLiteral("apk")
             << (op == PkgOp::Install ? QStringLiteral("add")
                                     : op == PkgOp::Update ? QStringLiteral("upgrade")
                                                           : QStringLiteral("del"))
             << package;
    } else if (which(QStringLiteral("xbps-install")) || which(QStringLiteral("xbps-remove"))) {
        if (op == PkgOp::Remove) {
            if (!which(QStringLiteral("xbps-remove"))) {
                return {};
            }
            argv << QStringLiteral("xbps-remove") << QStringLiteral("-R") << package;
        } else {
            if (!which(QStringLiteral("xbps-install"))) {
                return {};
            }
            argv << QStringLiteral("xbps-install")
                 << (op == PkgOp::Install ? QStringLiteral("-Sy") : QStringLiteral("-Syu"))
                 << package;
        }
    } else {
        return {};
    }
    return argv;
}

QJsonObject loadFflags(const AppPaths& paths) {
    QFile file(paths.fflagsFile);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    return document.isObject() ? document.object() : QJsonObject();
}

bool saveFflags(const AppPaths& paths, const QJsonObject& fflags, QString* error) {
    if (!QDir().mkpath(paths.configDir)) {
        if (error) {
            *error = QStringLiteral("couldn't create %1").arg(paths.configDir);
        }
        return false;
    }
    if (QFileInfo::exists(paths.fflagsFile)) {
        QFile::remove(paths.fflagsFile + QStringLiteral(".bak"));
        QFile::copy(paths.fflagsFile, paths.fflagsFile + QStringLiteral(".bak"));
    }
    QFile file(paths.fflagsFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) {
            *error = file.errorString();
        }
        return false;
    }
    QByteArray bytes = QJsonDocument(fflags).toJson(QJsonDocument::Indented);
    bytes.append('\n');
    if (file.write(bytes) != bytes.size()) {
        if (error) {
            *error = file.errorString();
        }
        return false;
    }
    return true;
}

QString yamlGet(const QString& text, const QStringList& keys) {
    const QStringList lines = splitLines(text);
    const int line = yamlLocate(lines, keys);
    if (line < 0) {
        return {};
    }
    const YamlKey entry = yamlLineKey(lines.at(line));
    if (!entry.ok) {
        return {};
    }
    return yamlScalar(entry.rest);
}

QString yamlSet(const QString& text, const QStringList& keys, const QString& value) {
    if (keys.isEmpty()) {
        return text;
    }

    QStringList lines = splitLines(text);
    const QString lastKey = keys.last();

    int line = yamlLocate(lines, keys);
    if (line >= 0) {
        const YamlKey entry = yamlLineKey(lines.at(line));
        const int indent = entry.ok ? entry.indent : 0;
        const bool isSection = entry.ok && yamlScalar(entry.rest).isEmpty();
        lines[line] = spaces(indent) + lastKey + QStringLiteral(": ") + value;
        if (isSection) {
            int j = line + 1;
            while (j < lines.size()) {
                const YamlKey child = yamlLineKey(lines.at(j));
                if (child.ok && child.indent > indent) {
                    lines.removeAt(j);
                } else {
                    break;
                }
            }
        }
    } else {
        int prefix = keys.size() - 1;
        while (prefix > 0 && yamlLocate(lines, keys.mid(0, prefix)) < 0) {
            --prefix;
        }

        if (prefix == 0) {
            while (!lines.isEmpty() && lines.last().trimmed().isEmpty()) {
                lines.removeLast();
            }
            if (!lines.isEmpty()) {
                lines.append(QString());
            }
            for (int i = 0; i < keys.size(); ++i) {
                const int indent = i * 2;
                if (i + 1 == keys.size()) {
                    lines.append(spaces(indent) + keys.at(i) + QStringLiteral(": ") + value);
                } else {
                    lines.append(spaces(indent) + keys.at(i) + QStringLiteral(":"));
                }
            }
        } else {
            const int parentLine = yamlLocate(lines, keys.mid(0, prefix));
            const YamlKey parent = yamlLineKey(lines.at(parentLine));
            const int parentIndent = parent.ok ? parent.indent : 0;
            int sectionEnd = parentLine + 1;
            while (sectionEnd < lines.size()) {
                const YamlKey entry = yamlLineKey(lines.at(sectionEnd));
                if (entry.ok && entry.indent <= parentIndent) {
                    break;
                }
                ++sectionEnd;
            }

            int childIndent = parentIndent + 2;
            for (int i = parentLine + 1; i < sectionEnd; ++i) {
                const YamlKey entry = yamlLineKey(lines.at(i));
                if (entry.ok && entry.indent > parentIndent) {
                    childIndent = entry.indent;
                    break;
                }
            }

            const QStringList remaining = keys.mid(prefix);
            for (int i = 0; i < remaining.size(); ++i) {
                const int indent = childIndent + i * 2;
                const QString lineText = (i + 1 == remaining.size())
                                             ? spaces(indent) + remaining.at(i) + QStringLiteral(": ") + value
                                             : spaces(indent) + remaining.at(i) + QStringLiteral(":");
                lines.insert(sectionEnd + i, lineText);
            }
        }
    }

    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

QJsonValue coerceValue(const QString& text) {
    const QString trimmed = text.trimmed();
    const QString lower = trimmed.toLower();
    if (lower == QStringLiteral("true")) {
        return true;
    }
    if (lower == QStringLiteral("false")) {
        return false;
    }
    bool ok = false;
    const qlonglong integer = trimmed.toLongLong(&ok);
    if (ok) {
        return static_cast<double>(integer);
    }
    return trimmed;
}

QString valueToString(const QJsonValue& value) {
    switch (value.type()) {
        case QJsonValue::Bool:
            return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
        case QJsonValue::Double: {
            const double number = value.toDouble();
            if (number == static_cast<double>(static_cast<qlonglong>(number))) {
                return QString::number(static_cast<qlonglong>(number));
            }
            return QString::number(number, 'g', 15);
        }
        case QJsonValue::String:
            return value.toString();
        case QJsonValue::Null:
        case QJsonValue::Array:
        case QJsonValue::Object:
        case QJsonValue::Undefined:
        default:
            return {};
    }
}

QVector<KnownFlag> knownFlags() {
    static const QVector<KnownFlag> flags = {
        {"DFIntCSGLevelOfDetailSwitchingDistance", "400", "Master LOD culling distance for CSG models. Lower = better FPS."},
        {"DFIntCSGLevelOfDetailSwitchingDistanceL12", "200", "LOD distance for Graphics Quality 1-2."},
        {"DFIntCSGLevelOfDetailSwitchingDistanceL23", "350", "LOD distance for Graphics Quality 2-3."},
        {"DFIntCSGLevelOfDetailSwitchingDistanceL34", "500", "LOD distance for Graphics Quality 3-4."},
        {"FIntDebugForceMSAASamples", "2", "Forces MSAA anti-aliasing (1, 2 or 4)."},
        {"DFFlagDebugPauseVoxelizer", "true", "Pauses voxel lighting/shadows/AO. Big FPS boost."},
        {"FFlagDebugSkyGray", "false", "Replaces the skybox with flat gray to remove sky shader cost."},
        {"DFIntDebugFRMQualityLevelOverride", "10", "Overrides the graphics level slider (0-21)."},
        {"FIntFRMMaxGrassDistance", "200", "Max render distance for grass. 0 disables grass."},
        {"FIntFRMMinGrassDistance", "0", "Distance where grass starts rendering."},
        {"DFFlagTextureQualityOverrideEnabled", "true", "Enables manual control over texture resolution."},
        {"DFIntTextureQualityOverride", "2", "Texture quality: 0 (lowest) to 3 (max). 3 may crash GPUs with <=4GB VRAM."},
        {"FIntGrassMovementReducedMotionFactor", "50", "Grass sway intensity. 0 = frozen."},
    };
    return flags;
}

QVector<Preset> builtInPresets() {
    return {
        {QStringLiteral("Low-End / VRAM Fix"),
         QJsonObject{
             {"DFFlagTextureQualityOverrideEnabled", true},
             {"DFIntTextureQualityOverride", 1},
             {"DFIntCSGLevelOfDetailSwitchingDistance", 100},
             {"DFIntCSGLevelOfDetailSwitchingDistanceL12", 75},
             {"DFIntCSGLevelOfDetailSwitchingDistanceL23", 100},
             {"DFIntCSGLevelOfDetailSwitchingDistanceL34", 150},
             {"DFFlagDebugPauseVoxelizer", true},
             {"FIntFRMMaxGrassDistance", 0},
             {"FIntGrassMovementReducedMotionFactor", 0},
             {"FFlagDebugSkyGray", true},
         }},
        {QStringLiteral("Balanced / Mid-Range"),
         QJsonObject{
             {"DFFlagTextureQualityOverrideEnabled", true},
             {"DFIntTextureQualityOverride", 2},
             {"DFIntCSGLevelOfDetailSwitchingDistance", 400},
             {"DFIntCSGLevelOfDetailSwitchingDistanceL12", 200},
             {"DFIntCSGLevelOfDetailSwitchingDistanceL23", 350},
             {"DFIntCSGLevelOfDetailSwitchingDistanceL34", 500},
             {"FIntDebugForceMSAASamples", 2},
             {"FIntFRMMaxGrassDistance", 200},
             {"FIntGrassMovementReducedMotionFactor", 50},
         }},
        {QStringLiteral("Maximum Fidelity"),
         QJsonObject{
             {"DFFlagTextureQualityOverrideEnabled", true},
             {"DFIntTextureQualityOverride", 3},
             {"DFIntCSGLevelOfDetailSwitchingDistance", 1000},
             {"DFIntCSGLevelOfDetailSwitchingDistanceL34", 1000},
             {"FIntDebugForceMSAASamples", 4},
             {"DFIntDebugFRMQualityLevelOverride", 21},
         }},
    };
}

QString parseDumpedTexture(const QString& fileName) {
    static const QRegularExpression pattern(
        QStringLiteral("^([0-9a-fA-F]{16})_[0-9]+x[0-9]+\\.png$"));
    const QRegularExpressionMatch match = pattern.match(fileName);
    return match.hasMatch() ? match.captured(1).toLower() : QString();
}

bool prepareSlot(int slot, RuntimeFlavor flavor, QString* error) {
    const QString home = slotHome(slot);
    if (!QDir().mkpath(home)) {
        if (error) {
            *error = QStringLiteral("couldn't create %1").arg(home);
        }
        return false;
    }
    seedSlot(home, flavor);
    if (isNative(flavor)) {
        return prepareNativeLauncher(home, error);
    }
    return true;
}

QProcess* createSlotProcess(int slot, RuntimeFlavor flavor, QObject* parent, QString* error) {
    const QString home = slotHome(slot);
    auto* process = new QProcess(parent);
    process->setProcessChannelMode(QProcess::MergedChannels);

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    if (isNative(flavor)) {
        environment.insert(QStringLiteral("HOME"), home);
        environment.insert(QStringLiteral("XDG_CONFIG_HOME"), home + QStringLiteral("/.config"));
        environment.insert(QStringLiteral("XDG_DATA_HOME"), home + QStringLiteral("/.local/share"));
        environment.insert(QStringLiteral("XDG_CACHE_HOME"), home + QStringLiteral("/.cache"));
        environment.insert(QStringLiteral("XDG_STATE_HOME"), home + QStringLiteral("/.local/state"));
        process->setProgram(home + QStringLiteral("/bin/mocktail"));
        process->setArguments({});
    } else {
        environment.insert(QStringLiteral("HOME"), realHome());
        environment.insert(QStringLiteral("XDG_DATA_HOME"), xdgDataHome());
        environment.insert(QStringLiteral("XDG_CONFIG_HOME"), xdgConfigHome());
        environment.insert(QStringLiteral("XDG_CACHE_HOME"), xdgCacheHome());
        process->setProgram(QStringLiteral("flatpak"));
        process->setArguments({
            QStringLiteral("run"),
            QStringLiteral("--filesystem=") + home,
            QStringLiteral("--env=HOME=") + home,
            QStringLiteral("--env=XDG_CONFIG_HOME=") + home + QStringLiteral("/.config"),
            QStringLiteral("--env=XDG_DATA_HOME=") + home + QStringLiteral("/.local/share"),
            QStringLiteral("--env=XDG_CACHE_HOME=") + home + QStringLiteral("/.cache"),
            QStringLiteral("--env=XDG_STATE_HOME=") + home + QStringLiteral("/.local/state"),
            appId(flavor),
        });
    }

    process->setProcessEnvironment(environment);
    process->start();
    if (!process->waitForStarted(5000)) {
        if (error) {
            *error = process->errorString();
        }
        delete process;
        return nullptr;
    }
    return process;
}

void runStreaming(const QStringList& argv,
                  QObject* parent,
                  std::function<void(const QString&)> onLine,
                  std::function<void(int)> onDone) {
    if (argv.isEmpty()) {
        QTimer::singleShot(0, parent, [onDone] {
            if (onDone) {
                onDone(-1);
            }
        });
        return;
    }

    auto* process = new QProcess(parent);
    process->setProgram(argv.first());
    process->setArguments(argv.mid(1));
    process->setProcessChannelMode(QProcess::MergedChannels);

    auto buffer = std::make_shared<QString>();
    auto finished = std::make_shared<bool>(false);

    const auto emitLine = [onLine](QString line) {
        if (line.endsWith(QLatin1Char('\r'))) {
            line.chop(1);
        }
        if (onLine) {
            onLine(line);
        }
    };

    QObject::connect(process, &QProcess::readyRead, process, [process, buffer, emitLine] {
        *buffer += QString::fromLocal8Bit(process->readAll());
        int newline = -1;
        while ((newline = buffer->indexOf(QLatin1Char('\n'))) >= 0) {
            const QString line = buffer->left(newline);
            buffer->remove(0, newline + 1);
            emitLine(line);
        }
    });

    const auto finish = [process, buffer, finished, emitLine, onDone](int code) {
        if (*finished) {
            return;
        }
        *finished = true;
        if (!buffer->isEmpty()) {
            emitLine(*buffer);
            buffer->clear();
        }
        if (onDone) {
            onDone(code);
        }
        process->deleteLater();
    };

    QObject::connect(process, &QProcess::finished, process,
                     [finish](int code, QProcess::ExitStatus status) {
                         finish(status == QProcess::NormalExit ? code : -1);
                     });
    QObject::connect(process, &QProcess::errorOccurred, process,
                     [process, finish, emitLine](QProcess::ProcessError error) {
                         if (error == QProcess::FailedToStart) {
                             emitLine(QStringLiteral("Failed to start %1: %2")
                                          .arg(process->program(), process->errorString()));
                             finish(127);
                         }
                     });

    process->start();
}

QString findExecutable(const QString& name) {
    return QStandardPaths::findExecutable(name);
}

bool which(const QString& name) {
    return !findExecutable(name).isEmpty();
}

}  // namespace lemonyde
