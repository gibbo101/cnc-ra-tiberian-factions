#include "function.h"
#include "tf_grid.h"
#include "tf_hpath.h"
#include "tf_megamap.h"
#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

namespace {

const int SECTOR = 16;
const int SECTORS = MAP_CELL_W / SECTOR;
const int SECTOR_COUNT = SECTORS * SECTORS;
const int SECTOR_CELLS = SECTOR * SECTOR;
const int MAX_NODES = 32; // a border of 16 cells holds at most 8 entrances
const int NODE_IDS = SECTOR_COUNT * MAX_NODES;
const int GOAL = NODE_IDS;
const unsigned short NO_ROUTE = 0xFFFF;
const int STRAIGHT = 10; // tenths of a cell, as A* costs a straight and a diagonal step
const int DIAGONAL = 14;
const int SHORT_SPAN = 6; // an opening this wide or less gets one entrance in its middle, a wider one one at each end

// Entrance cells of one sector and the cost between each pair inside it.
struct Sector
{
    int count;
    CELL cell[MAX_NODES];
    unsigned short cost[MAX_NODES][MAX_NODES];
    unsigned short pass[SECTOR]; // a row of passability bits each
};

struct Graph
{
    bool stale = true;
    int side = 0; // sectors per side the graph was last checked over
    Sector sectors[SECTOR_COUNT];
};

Graph Graphs[MZONE_COUNT];

inline CELL Cell_At(int x, int y)
{
    return (CELL)y * MAP_CELL_W + x;
}

inline int Octile(CELL a, CELL b)
{
    int dx = abs((int)Cell_X(a) - (int)Cell_X(b));
    int dy = abs((int)Cell_Y(a) - (int)Cell_Y(b));
    return STRAIGHT * std::max(dx, dy) + (DIAGONAL - STRAIGHT) * std::min(dx, dy);
}

// Ground the zones count as passable for mzone: inside the map, buildings and units ignored.
bool Passable(int x, int y, MZoneType mzone)
{
    if (x < Map.MapCellX || x >= Map.MapCellX + Map.MapCellWidth || y < Map.MapCellY
        || y >= Map.MapCellY + Map.MapCellHeight) {
        return false;
    }
    return Map[Cell_At(x, y)].Zones[mzone] != 0;
}

void Add_Node(Sector& sector, CELL cell)
{
    for (int i = 0; i < sector.count; i++) {
        if (sector.cell[i] == cell) {
            return;
        }
    }
    if (sector.count < MAX_NODES) {
        sector.cell[sector.count++] = cell;
    }
}

// Adds the entrances along one border, from (x, y) stepping by (step_x, step_y), where the cell (out_x, out_y)
// across is open too. A neighbour walks its side of the border the same way, so the two place twin entrances.
void Add_Border(Sector& sector, int x, int y, int step_x, int step_y, int out_x, int out_y, MZoneType mzone)
{
    int start = -1;
    for (int i = 0; i <= SECTOR; i++) {
        int cx = x + step_x * i;
        int cy = y + step_y * i;
        bool open = i < SECTOR && Passable(cx, cy, mzone) && Passable(cx + out_x, cy + out_y, mzone);
        if (open && start < 0) {
            start = i;
        } else if (!open && start >= 0) {
            int end = i - 1;
            if (end - start + 1 <= SHORT_SPAN) {
                int mid = (start + end) / 2;
                Add_Node(sector, Cell_At(x + step_x * mid, y + step_y * mid));
            } else {
                Add_Node(sector, Cell_At(x + step_x * start, y + step_y * start));
                Add_Node(sector, Cell_At(x + step_x * end, y + step_y * end));
            }
            start = -1;
        }
    }
}

// Cost from `from` to every cell of the sector over its passable cells, NO_ROUTE where there is none.
void Sector_Costs(const Sector& sector, int x0, int y0, CELL from, unsigned short* cost)
{
    for (int i = 0; i < SECTOR_CELLS; i++) {
        cost[i] = NO_ROUTE;
    }
    typedef std::pair<int, int> Entry;
    static std::vector<Entry> heap;
    heap.clear();
    int start = ((int)Cell_Y(from) - y0) * SECTOR + ((int)Cell_X(from) - x0);
    cost[start] = 0;
    heap.push_back(Entry(0, start));
    while (!heap.empty()) {
        std::pop_heap(heap.begin(), heap.end(), std::greater<Entry>());
        Entry entry = heap.back();
        heap.pop_back();
        if (entry.first > cost[entry.second]) {
            continue;
        }
        int lx = entry.second % SECTOR;
        int ly = entry.second / SECTOR;
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                int nx = lx + dx;
                int ny = ly + dy;
                if ((dx == 0 && dy == 0) || nx < 0 || nx >= SECTOR || ny < 0 || ny >= SECTOR
                    || !(sector.pass[ny] & (1 << nx))) {
                    continue;
                }
                int next = entry.first + ((dx != 0 && dy != 0) ? DIAGONAL : STRAIGHT);
                int at = ny * SECTOR + nx;
                if (next < cost[at]) {
                    cost[at] = (unsigned short)next;
                    heap.push_back(Entry(next, at));
                    std::push_heap(heap.begin(), heap.end(), std::greater<Entry>());
                }
            }
        }
    }
}

inline int Local_Index(CELL cell, int x0, int y0)
{
    return ((int)Cell_Y(cell) - y0) * SECTOR + ((int)Cell_X(cell) - x0);
}

void Build_Sector(Graph& graph, int s, MZoneType mzone)
{
    Sector& sector = graph.sectors[s];
    int x0 = (s % SECTORS) * SECTOR;
    int y0 = (s / SECTORS) * SECTOR;
    sector.count = 0;
    if (x0 + SECTOR < MAP_CELL_W) {
        Add_Border(sector, x0 + SECTOR - 1, y0, 0, 1, 1, 0, mzone);
    }
    if (x0 > 0) {
        Add_Border(sector, x0, y0, 0, 1, -1, 0, mzone);
    }
    if (y0 + SECTOR < MAP_CELL_H) {
        Add_Border(sector, x0, y0 + SECTOR - 1, 1, 0, 0, 1, mzone);
    }
    if (y0 > 0) {
        Add_Border(sector, x0, y0, 1, 0, 0, -1, mzone);
    }
    unsigned short local[SECTOR_CELLS];
    for (int i = 0; i < sector.count; i++) {
        Sector_Costs(sector, x0, y0, sector.cell[i], local);
        for (int j = 0; j < sector.count; j++) {
            sector.cost[i][j] = local[Local_Index(sector.cell[j], x0, y0)];
        }
    }
}

// Rebuilds the sectors whose passability changed since the last check, and their four neighbours, whose
// entrances on the shared borders depend on it.
void Refresh(Graph& graph, MZoneType mzone)
{
    if (!graph.stale) {
        return;
    }
    TF_Megamap_Timer tf_timer(18);
    int side = (TF_Grid_Scan_Side() + SECTOR - 1) / SECTOR;
    bool all = side != graph.side;
    static bool changed[SECTOR_COUNT];
    static bool rebuild[SECTOR_COUNT];
    memset(changed, 0, sizeof(changed));
    memset(rebuild, 0, sizeof(rebuild));
    for (int sy = 0; sy < side; sy++) {
        for (int sx = 0; sx < side; sx++) {
            Sector& sector = graph.sectors[sy * SECTORS + sx];
            for (int row = 0; row < SECTOR; row++) {
                unsigned short bits = 0;
                for (int col = 0; col < SECTOR; col++) {
                    if (Passable(sx * SECTOR + col, sy * SECTOR + row, mzone)) {
                        bits |= (unsigned short)(1 << col);
                    }
                }
                if (all || bits != sector.pass[row]) {
                    changed[sy * SECTORS + sx] = true;
                }
                sector.pass[row] = bits;
            }
        }
    }
    for (int sy = 0; sy < side; sy++) {
        for (int sx = 0; sx < side; sx++) {
            if (!changed[sy * SECTORS + sx]) {
                continue;
            }
            rebuild[sy * SECTORS + sx] = true;
            if (sx > 0) {
                rebuild[sy * SECTORS + sx - 1] = true;
            }
            if (sx + 1 < side) {
                rebuild[sy * SECTORS + sx + 1] = true;
            }
            if (sy > 0) {
                rebuild[(sy - 1) * SECTORS + sx] = true;
            }
            if (sy + 1 < side) {
                rebuild[(sy + 1) * SECTORS + sx] = true;
            }
        }
    }
    for (int s = 0; s < SECTOR_COUNT; s++) {
        if (rebuild[s]) {
            Build_Sector(graph, s, mzone);
        } else if (s % SECTORS >= side || s / SECTORS >= side) {
            graph.sectors[s].count = 0;
        }
    }
    graph.side = side;
    graph.stale = false;
}

int Sector_Of(CELL cell)
{
    return ((int)Cell_Y(cell) / SECTOR) * SECTORS + ((int)Cell_X(cell) / SECTOR);
}

int Node_At(const Sector& sector, CELL cell)
{
    for (int i = 0; i < sector.count; i++) {
        if (sector.cell[i] == cell) {
            return i;
        }
    }
    return -1;
}

} // namespace

void TF_HPath_Zones_Changed(int method)
{
    for (int mzone = MZONE_FIRST; mzone < MZONE_COUNT; mzone++) {
        if (method & (1 << mzone)) {
            Graphs[mzone].stale = true;
            if (TF_Grid_Scan_Side() > 128) {
                Refresh(Graphs[mzone], (MZoneType)mzone);
            }
        }
    }
}

CELL TF_HPath_Waypoint(CELL source, CELL dest, MZoneType mzone)
{
    if (TF_Grid_Scan_Side() <= 128 || (unsigned)mzone >= MZONE_COUNT || (unsigned)source >= MAP_CELL_TOTAL
        || (unsigned)dest >= MAP_CELL_TOTAL) {
        return TF_HPATH_DIRECT;
    }
    int sx = Cell_X(source);
    int sy = Cell_Y(source);
    if (std::max(abs(sx - (int)Cell_X(dest)), abs(sy - (int)Cell_Y(dest))) <= TF_HPATH_REACH) {
        return TF_HPATH_DIRECT;
    }
    if (!Passable(sx, sy, mzone) || !Passable(Cell_X(dest), Cell_Y(dest), mzone)) {
        return TF_HPATH_DIRECT;
    }
    if (Map[source].Zones[mzone] != Map[dest].Zones[mzone]) {
        TF_Megamap_Timer tf_timer(17);
        return TF_HPATH_UNREACHABLE;
    }

    TF_Megamap_Timer tf_timer(16);
    Graph& graph = Graphs[mzone];
    Refresh(graph, mzone);

    static int best[NODE_IDS + 1];
    static int parent[NODE_IDS + 1];
    static unsigned seen[NODE_IDS + 1];
    static unsigned done[NODE_IDS + 1];
    static unsigned search = 0;
    if (++search == 0) {
        memset(seen, 0, sizeof(seen));
        memset(done, 0, sizeof(done));
        search = 1;
    }
    typedef std::pair<int, int> Entry;
    static std::vector<Entry> open;
    open.clear();

    const int dest_sector = Sector_Of(dest);
    const Sector& goal_sector = graph.sectors[dest_sector];
    const int gx0 = (dest_sector % SECTORS) * SECTOR;
    const int gy0 = (dest_sector / SECTORS) * SECTOR;
    unsigned short to_goal[SECTOR_CELLS];
    Sector_Costs(goal_sector, gx0, gy0, dest, to_goal);

    const auto relax = [&](int id, int cost, int from, CELL cell) {
        if (seen[id] == search && cost >= best[id]) {
            return;
        }
        seen[id] = search;
        best[id] = cost;
        parent[id] = from;
        open.push_back(Entry(cost + (id == GOAL ? 0 : Octile(cell, dest)), id));
        std::push_heap(open.begin(), open.end(), std::greater<Entry>());
    };

    const int start_sector = Sector_Of(source);
    {
        const Sector& sector = graph.sectors[start_sector];
        const int x0 = (start_sector % SECTORS) * SECTOR;
        const int y0 = (start_sector / SECTORS) * SECTOR;
        unsigned short from_start[SECTOR_CELLS];
        Sector_Costs(sector, x0, y0, source, from_start);
        for (int i = 0; i < sector.count; i++) {
            unsigned short cost = from_start[Local_Index(sector.cell[i], x0, y0)];
            if (cost != NO_ROUTE) {
                relax(start_sector * MAX_NODES + i, cost, -1, sector.cell[i]);
            }
        }
    }

    bool found = false;
    while (!open.empty()) {
        std::pop_heap(open.begin(), open.end(), std::greater<Entry>());
        const int id = open.back().second;
        open.pop_back();
        if (done[id] == search) {
            continue;
        }
        done[id] = search;
        if (id == GOAL) {
            found = true;
            break;
        }
        const int s = id / MAX_NODES;
        const int i = id % MAX_NODES;
        const Sector& sector = graph.sectors[s];
        const CELL cell = sector.cell[i];
        const int cost = best[id];
        if (s == dest_sector) {
            unsigned short last = to_goal[Local_Index(cell, gx0, gy0)];
            if (last != NO_ROUTE) {
                relax(GOAL, cost + last, id, dest);
            }
        }
        for (int j = 0; j < sector.count; j++) {
            if (j != i && sector.cost[i][j] != NO_ROUTE) {
                relax(s * MAX_NODES + j, cost + sector.cost[i][j], id, sector.cell[j]);
            }
        }
        const int lx = (int)Cell_X(cell) % SECTOR;
        const int ly = (int)Cell_Y(cell) % SECTOR;
        const int across[4][3] = {{lx == SECTOR - 1, 1, 0}, {lx == 0, -1, 0}, {ly == SECTOR - 1, 0, 1}, {ly == 0, 0, -1}};
        for (int b = 0; b < 4; b++) {
            int nx = (int)Cell_X(cell) + across[b][1];
            int ny = (int)Cell_Y(cell) + across[b][2];
            if (!across[b][0] || nx < 0 || nx >= MAP_CELL_W || ny < 0 || ny >= MAP_CELL_H) {
                continue;
            }
            const CELL next = Cell_At(nx, ny);
            const int ns = Sector_Of(next);
            const int j = Node_At(graph.sectors[ns], next);
            if (j >= 0) {
                relax(ns * MAX_NODES + j, cost + STRAIGHT, id, next);
            }
        }
    }
    if (!found) {
        return TF_HPATH_DIRECT;
    }

    // The route's nodes run back from the goal; the waypoint is the last one, from the start, still within reach.
    static std::vector<CELL> route;
    route.clear();
    for (int id = parent[GOAL]; id >= 0; id = parent[id]) {
        route.push_back(graph.sectors[id / MAX_NODES].cell[id % MAX_NODES]);
    }
    CELL waypoint = TF_HPATH_DIRECT;
    for (int k = (int)route.size() - 1; k >= 0; k--) {
        if (std::max(abs(sx - (int)Cell_X(route[k])), abs(sy - (int)Cell_Y(route[k]))) > TF_HPATH_REACH) {
            break;
        }
        waypoint = route[k];
    }
    return waypoint;
}
