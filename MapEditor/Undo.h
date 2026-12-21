#pragma once

#include <unordered_set>
#include <vector>

#include "MapDataLayer.h"

// Undo works on "strokes".  Everything that changes between beginStroke() and
// endStroke() (one mouse drag, one fill, one menu command ...) is undone by a
// single Undo.  Only the tiles that really changed are remembered, so the cost
// is tiny compared with the old "copy the whole map" approach.
//
// Several strokes (e.g. clearing every layer) can be grouped with beginGroup() /
// endGroup() so that they are also undone in one go.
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
            Part part{ m_Layer, std::move(m_Current) };
            if (m_Grouping) {
                m_Group.parts.push_back(std::move(part));
            }
            else {
                Entry entry;
                entry.parts.push_back(std::move(part));
                push(std::move(entry));
            }
        }
        m_Current.clear();
        m_Touched.clear();
        m_Active = false;
        m_Layer = nullptr;
    }

    void beginGroup() {
        endStroke();
        endGroup();
        m_Grouping = true;
        m_Group.parts.clear();
    }

    void endGroup() {
        endStroke();
        if (m_Grouping && !m_Group.parts.empty()) {
            push(std::move(m_Group));
        }
        m_Group.parts.clear();
        m_Grouping = false;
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
        endGroup();
        if (m_Entries.empty()) {
            return false;
        }
        Entry entry = std::move(m_Entries.back());
        m_Entries.pop_back();
        for (auto part = entry.parts.rbegin(); part != entry.parts.rend(); ++part) {
            for (const Cell& cell : part->cells) {
                part->layer->setByIndexNoUndo(cell.index, cell.oldValue);
            }
        }
        return true;
    }

    // Must be called whenever layers are removed or resized or the map is replaced,
    // because the history holds pointers to layers.
    void clear() {
        m_Active = false;
        m_Grouping = false;
        m_Layer = nullptr;
        m_Current.clear();
        m_Touched.clear();
        m_Group.parts.clear();
        m_Entries.clear();
    }

private:

    struct Cell { int index; int oldValue; };
    struct Part { MapDataLayer* layer; std::vector<Cell> cells; };
    struct Entry { std::vector<Part> parts; };

    static constexpr size_t kMaxEntries = 500;

    void push(Entry&& entry) {
        m_Entries.push_back(std::move(entry));
        if (m_Entries.size() > kMaxEntries) {
            m_Entries.erase(m_Entries.begin());
        }
    }

    std::vector<Entry> m_Entries;
    Entry m_Group;
    std::vector<Cell> m_Current;
    std::unordered_set<int> m_Touched;
    MapDataLayer* m_Layer = nullptr;
    bool m_Active = false;
    bool m_Grouping = false;
};

// Groups several edits into one undo step:  { UndoScope scope(undo, layer); ... }
class UndoScope {
public:
    UndoScope(UndoManager& undo, MapDataLayer* layer) : m_Undo(undo) { m_Undo.beginStroke(layer); }
    ~UndoScope() { m_Undo.endStroke(); }
private:
    UndoManager& m_Undo;
};

// Several strokes (possibly on different layers) that undo together.
class UndoGroup {
public:
    explicit UndoGroup(UndoManager& undo) : m_Undo(undo) { m_Undo.beginGroup(); }
    ~UndoGroup() { m_Undo.endGroup(); }
private:
    UndoManager& m_Undo;
};
