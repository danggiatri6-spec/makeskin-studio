#include "ShapeEditorHistory.h"

#include <algorithm>

namespace makeskin {

ShapeEditorHistory::ShapeEditorHistory(int capacity)
    : m_capacity(std::max(2, capacity))
{
}

void ShapeEditorHistory::reset(const QJsonObject &initialState)
{
    m_states.clear();
    m_states.append(initialState);
    m_cursor = 0;
}

bool ShapeEditorHistory::push(const QJsonObject &state)
{
    if (m_cursor < 0) {
        reset(state);
        return true;
    }
    if (m_states.at(m_cursor) == state)
        return false;

    while (m_states.size() > m_cursor + 1)
        m_states.removeLast();
    m_states.append(state);
    m_cursor = m_states.size() - 1;

    while (m_states.size() > m_capacity) {
        m_states.removeFirst();
        --m_cursor;
    }
    return true;
}

bool ShapeEditorHistory::canUndo() const
{
    return m_cursor > 0;
}

bool ShapeEditorHistory::canRedo() const
{
    return m_cursor >= 0 && m_cursor + 1 < m_states.size();
}

QJsonObject ShapeEditorHistory::undo()
{
    if (canUndo())
        --m_cursor;
    return current();
}

QJsonObject ShapeEditorHistory::redo()
{
    if (canRedo())
        ++m_cursor;
    return current();
}

QJsonObject ShapeEditorHistory::current() const
{
    return m_cursor >= 0 && m_cursor < m_states.size()
        ? m_states.at(m_cursor) : QJsonObject{};
}

int ShapeEditorHistory::size() const
{
    return m_states.size();
}

int ShapeEditorHistory::cursor() const
{
    return m_cursor;
}

} // namespace makeskin
