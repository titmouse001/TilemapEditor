#pragma once

#include <unordered_set>
#include <vector>

#include "MapDataLayer.h"

// Undo works on "strokes".  Everything that changes between beginStroke() and
// endStroke() (one mouse drag, one fill, one menu command ...) is undone by a
// single Undo.  Only the tiles that really changed are remembered, my old way 
// did a "copy the whole map".
class UndoManager : public ITileChangeListener {
public:

    void beginStroke(MapDataLayer* layer) {
        endStroke();
        m_Layer = layer;
        m_Current.clear();
        m_Touched.clear();
        m_Active = (layer != nullptr);
    }

    void endStroke() {
        if (m_Active && !m_Current.empty()) {
            m_Entries.push_back({ m_Layer, std::move(m_Current) });
            if (m_Entries.size() > kMaxEntries) {
                m_Entries.erase(m_Entries.begin());
            }
        }
        m_Current.clear();
        m_Touched.clear();
        m_Active = false;
        m_Layer = nullptr;
    }

    void onTileChanged(MapDataLayer* layer, int cellIndex, int oldValue) override {
        if (!m_Active || layer != m_Layer) {
            return;
        }
        if (m_Touched.insert(cellIndex).second) {       // remember only the first (original) value
            m_Current.push_back({ cellIndex, oldValue });
        }
    }

    bool canUndo() const { return !m_Entries.empty(); }

    bool undo() {
        endStroke();
        if (m_Entries.empty()) {
            return false;
        }
        Entry entry = std::move(m_Entries.back());
        m_Entries.pop_back();
        for (const Cell& cell : entry.cells) {
            entry.layer->setByIndexNoUndo(cell.index, cell.oldValue);
        }
        return true;
    }

    // Must be called whenever layers are removed or resized or the map is replaced,
    // because the history holds pointers to layers.
    void clear() {
        m_Active = false;
        m_Layer = nullptr;
        m_Current.clear();
        m_Touched.clear();
        m_Entries.clear();
    }

private:

    struct Cell { int index; int oldValue; };
    struct Entry { MapDataLayer* layer; std::vector<Cell> cells; };

    static constexpr size_t kMaxEntries = 500;

    std::vector<Entry> m_Entries;
    std::vector<Cell> m_Current;
    std::unordered_set<int> m_Touched;
    MapDataLayer* m_Layer = nullptr;
    bool m_Active = false;
};

// Groups several edits into one undo step:  { UndoScope scope(undo, layer); ... }
class UndoScope {
public:
    UndoScope(UndoManager& undo, MapDataLayer* layer) : m_Undo(undo) { m_Undo.beginStroke(layer); }
    ~UndoScope() { m_Undo.endStroke(); }
private:
    UndoManager& m_Undo;
};
