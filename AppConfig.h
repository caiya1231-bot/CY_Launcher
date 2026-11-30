#ifndef APPCONFIG_H
#define APPCONFIG_H

#include <QString>
#include <QStringList>
#include <QVariant>
#include <QSettings>
#include <QCoreApplication>
#include <QDir>

/*
 * 配置读写统一入口。
 *
 * 历史包袱说明：早期版本用中文键名（如 Settings/数据源），在 Latn-1 代码页下
 * 落盘为 %UXXXX 转义形式。为兼容已存在的 settings.ini，这里统一采用
 * “ASCII 主键 + 旧中文键/转义键兜底”的读法，并同时写回两者，避免升级后设置丢失。
 */
namespace Cfg
{

inline QString iniPath()
{
    return QCoreApplication::applicationDirPath()
           + QDir::separator() + QString::fromUtf8("settings.ini");
}

inline QSettings *openIni()
{
    QSettings *s = new QSettings(iniPath(), QSettings::IniFormat);
    s->setIniCodec("UTF-8");
    return s;
}

// 旧版中文键 -> 现行 ASCII 键
inline QString legacyChineseKey(const QString &asciiKey)
{
    static const QList<QPair<QString, QString> > map = {
        qMakePair(QString::fromUtf8("Settings/DataSource"),     QString::fromUtf8("Settings/数据源")),
        qMakePair(QString::fromUtf8("Settings/HotkeyEnabled"),  QString::fromUtf8("Settings/全局快捷键")),
        qMakePair(QString::fromUtf8("Hotkey/TriggerType"),      QString::fromUtf8("Hotkey/触发类型")),
        qMakePair(QString::fromUtf8("Hotkey/Modifiers"),        QString::fromUtf8("Hotkey/修饰键")),
        qMakePair(QString::fromUtf8("Hotkey/Key"),              QString::fromUtf8("Hotkey/按键")),
        qMakePair(QString::fromUtf8("Hotkey/DisplayText"),      QString::fromUtf8("Hotkey/显示文本")),
        qMakePair(QString::fromUtf8("UI/AccentColor"),          QString::fromUtf8("UI/主题颜色")),
        qMakePair(QString::fromUtf8("UI/IconSize"),             QString::fromUtf8("UI/图标大小")),
        qMakePair(QString::fromUtf8("UI/GridWidth"),            QString::fromUtf8("UI/格子宽度")),
        qMakePair(QString::fromUtf8("UI/GridHeight"),           QString::fromUtf8("UI/格子高度")),
        qMakePair(QString::fromUtf8("UI/BackgroundImage"),      QString::fromUtf8("UI/背景图片")),
        qMakePair(QString::fromUtf8("UI/BackgroundOpacity"),    QString::fromUtf8("UI/背景透明度")),
        qMakePair(QString::fromUtf8("UI/SingleClickLaunch"),    QString::fromUtf8("UI/单击启动")),
        qMakePair(QString::fromUtf8("UI/WindowGeometry"),       QString::fromUtf8("UI/窗口位置")),
        qMakePair(QString::fromUtf8("UI/DarkMode"),             QString::fromUtf8("UI/深色模式")),
        qMakePair(QString::fromUtf8("UI/FrostedGlass"),         QString::fromUtf8("UI/磨砂玻璃"))
    };
    for (int i = 0; i < map.size(); ++i)
        if (map.at(i).first == asciiKey)
            return map.at(i).second;
    return QString();
}

// 旧版在 Latin-1 代码页下写出的 %U 转义键（仅对关键项兜底）
inline QString legacyEscapedKey(const QString &asciiKey)
{
    if (asciiKey == QString::fromUtf8("Settings/DataSource"))
        return QString::fromUtf8("Settings/%U6570%U636E%U6E90");
    if (asciiKey == QString::fromUtf8("Settings/HotkeyEnabled"))
        return QString::fromUtf8("Settings/%U5168%U5C40%U5FEB%U6377%U952E");
    if (asciiKey == QString::fromUtf8("UI/AccentColor"))
        return QString::fromUtf8("UI/%U4E3B%U9898%U989C%U8272");
    if (asciiKey == QString::fromUtf8("UI/IconSize"))
        return QString::fromUtf8("UI/%U56FE%U6807%U5927%U5C0F");
    return QString();
}

inline QVariant read(QSettings &s, const QString &asciiKey, const QVariant &def = QVariant())
{
    QVariant v = s.value(asciiKey);
    if (v.isValid()) return v;

    const QString cnKey = legacyChineseKey(asciiKey);
    if (!cnKey.isEmpty()) {
        v = s.value(cnKey);
        if (v.isValid()) return v;
    }
    const QString escKey = legacyEscapedKey(asciiKey);
    if (!escKey.isEmpty()) {
        v = s.value(escKey);
        if (v.isValid()) return v;
    }
    return def;
}

inline void write(QSettings &s, const QString &asciiKey, const QVariant &v)
{
    s.setValue(asciiKey, v);
    const QString cnKey = legacyChineseKey(asciiKey);
    if (!cnKey.isEmpty())
        s.setValue(cnKey, v);          // 兼容仍在读旧键名的老版本
}

// ---- 键名常量 ----
namespace Key {
inline const char *DataSource()        { return "Settings/DataSource"; }
inline const char *HotkeyEnabled()     { return "Settings/HotkeyEnabled"; }
inline const char *TriggerType()       { return "Hotkey/TriggerType"; }
inline const char *HotkeyModifiers()   { return "Hotkey/Modifiers"; }
inline const char *HotkeyKey()         { return "Hotkey/Key"; }
inline const char *HotkeyDisplay()     { return "Hotkey/DisplayText"; }
inline const char *AccentColor()       { return "UI/AccentColor"; }
inline const char *IconSize()          { return "UI/IconSize"; }
inline const char *GridWidth()         { return "UI/GridWidth"; }
inline const char *GridHeight()        { return "UI/GridHeight"; }
inline const char *BackgroundImage()   { return "UI/BackgroundImage"; }
inline const char *BackgroundOpacity() { return "UI/BackgroundOpacity"; }
inline const char *SingleClickLaunch() { return "UI/SingleClickLaunch"; }
inline const char *WindowGeometry()    { return "UI/WindowGeometry"; }
inline const char *DarkMode()          { return "UI/DarkMode"; }
inline const char *FrostedGlass()      { return "UI/FrostedGlass"; }
} // namespace Key

} // namespace Cfg

#endif // APPCONFIG_H
