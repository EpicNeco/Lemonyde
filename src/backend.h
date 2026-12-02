// Lemonyde — system integration shared by the Qt pages.
//
// This is the direct C++ counterpart of the launcher logic that used to live
// in main.rs: install-flavor detection, Mocktail paths, FFlag/config I/O,
// package-manager commands, texture dumps, and isolated instance slots.

#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

class QObject;
class QProcess;

namespace lemonyde {

inline constexpr const char* kAppId = "io.github.epicneco.Lemonyde";
inline constexpr const char* kMocktailAppId = "space.bigrat.mocktail";
inline constexpr const char* kNightcapAppId = "io.github.CoderDayton.nightcap";
inline constexpr const char* kVersion = "2.0.0";

enum class RuntimeFlavor {
    MocktailFlatpak,
    MocktailNative,
    NightcapFlatpak,
    NightcapNative,
    None,
};

enum class PkgOp { Install, Update, Remove };

struct AppPaths {
    QString configDir;
    QString dataDir;
    QString fflagsFile;
    QString settingsFile;
    QString textureOverrides;
    QString textureDumps;

    static AppPaths forFlavor(RuntimeFlavor flavor);
};

struct KnownFlag {
    const char* name;
    const char* defaultValue;
    const char* tip;
};

struct Preset {
    QString name;
    QJsonObject values;
};

QString realHome();
QString xdgDataHome();
QString xdgConfigHome();
QString xdgCacheHome();
QString instancesDir();
QString slotHome(int slot);

RuntimeFlavor detectRuntimeFlavor();
bool isNative(RuntimeFlavor flavor);
QString appId(RuntimeFlavor flavor);
QString packageName(RuntimeFlavor flavor);
QString displayName(RuntimeFlavor flavor);
QString flavorVersion(RuntimeFlavor flavor);
int runningInstanceCount(RuntimeFlavor flavor);
bool flatpakPresent();

QStringList launchArgv(RuntimeFlavor flavor, const QString& textureDumpDir = QString());
QStringList nativePkgArgv(PkgOp op, RuntimeFlavor flavor);

QJsonObject loadFflags(const AppPaths& paths);
bool saveFflags(const AppPaths& paths, const QJsonObject& fflags, QString* error);
QString yamlGet(const QString& text, const QStringList& keys);
QString yamlSet(const QString& text, const QStringList& keys, const QString& value);
QJsonValue coerceValue(const QString& text);
QString valueToString(const QJsonValue& value);

QVector<KnownFlag> knownFlags();
QVector<Preset> builtInPresets();

QString parseDumpedTexture(const QString& fileName);

bool prepareSlot(int slot, RuntimeFlavor flavor, QString* error);
QProcess* createSlotProcess(int slot, RuntimeFlavor flavor, QObject* parent, QString* error);

void runStreaming(const QStringList& argv,
                  QObject* parent,
                  std::function<void(const QString&)> onLine,
                  std::function<void(int)> onDone);

QString findExecutable(const QString& name);
bool which(const QString& name);

}  // namespace lemonyde
