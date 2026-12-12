#pragma once

#include <QJsonObject>
#include <QVector>

namespace makeskin {

// Bounded, value-based history for a complete Shape Editor state snapshot.
// The snapshot is intentionally UI-agnostic so presets and Undo/Redo share
// the same serialization contract.
class ShapeEditorHistory
{
public:
    explicit ShapeEditorHistory(int capacity = 100);

    void reset(const QJsonObject &initialState = {});
    bool push(const QJsonObject &state);
    bool canUndo() const;
    bool canRedo() const;
    QJsonObject undo();
    QJsonObject redo();
    QJsonObject current() const;
    int size() const;
    int cursor() const;

private:
    int m_capacity;
    QVector<QJsonObject> m_states;
    int m_cursor = -1;
};

} // namespace makeskin
