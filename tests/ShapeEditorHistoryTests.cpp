#include "material/ShapeEditorHistory.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QDebug>

static bool check(bool value, const char *message)
{
    if (!value) qCritical() << "FAILED:" << message;
    return value;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    makeskin::ShapeEditorHistory history(3);
    const QJsonObject a{{"nose", 0}, {"height", 50}};
    const QJsonObject b{{"nose", 20}, {"height", 50}};
    const QJsonObject c{{"nose", 20}, {"height", 80}};
    const QJsonObject d{{"nose", 35}, {"height", 80}};

    history.reset(a);
    if (!check(!history.canUndo() && !history.canRedo(), "initial state has no history")) return 1;
    if (!check(!history.push(a), "identical snapshots are ignored")) return 1;
    history.push(b);
    history.push(c);
    if (!check(history.undo() == b, "undo restores previous full snapshot")) return 1;
    if (!check(history.redo() == c, "redo restores next full snapshot")) return 1;
    history.undo();
    history.push(d);
    if (!check(!history.canRedo(), "new edit discards redo branch")) return 1;
    if (!check(history.current() == d, "new branch becomes current")) return 1;

    history.push(a);
    if (!check(history.size() == 3, "history respects capacity")) return 1;
    if (!check(history.undo() == d, "oldest entry is trimmed without losing current chain")) return 1;
    return 0;
}
