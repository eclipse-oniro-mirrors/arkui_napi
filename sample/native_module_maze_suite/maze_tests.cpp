/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_api.h"
#include "napi/native_node_api.h"

// This suite carves perfect mazes with an iterative DFS driven by a seeded
// LCG, then solves them with BFS. Each case verifies the spanning-tree edge
// count, wall-mask symmetry between neighbours, full reachability, and that
// the extracted path only crosses open walls. BFS distances are cross-checked
// against an independent relaxation solver, and a sealed-cell fixture must be
// reported unreachable (negative path).

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_MAZE_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Grid Size Cycle ---
constexpr size_t K_MAZE_SIDE_CYCLE = 3;
constexpr size_t K_MAZE_SIDE_SMALL = 4;
constexpr size_t K_MAZE_MAX_CELLS = 36;
constexpr size_t K_SIZE_ONE = 1;

// --- Wall Masks & Directions ---
constexpr int32_t K_WALL_NORTH = 1;
constexpr int32_t K_WALL_EAST = 2;
constexpr int32_t K_WALL_SOUTH = 4;
constexpr int32_t K_WALL_WEST = 8;
constexpr int32_t K_WALL_ALL = 15;
constexpr size_t K_DIR_COUNT = 4;
constexpr int32_t K_DIR_DR[K_DIR_COUNT] = {-1, 0, 1, 0};
constexpr int32_t K_DIR_DC[K_DIR_COUNT] = {0, 1, 0, -1};
constexpr int32_t K_DIR_WALL[K_DIR_COUNT] = {K_WALL_NORTH, K_WALL_EAST, K_WALL_SOUTH, K_WALL_WEST};
constexpr int32_t K_DIR_OPPOSITE[K_DIR_COUNT] = {K_WALL_SOUTH, K_WALL_WEST, K_WALL_NORTH, K_WALL_EAST};

// --- LCG & Cell Selection ---
constexpr uint32_t K_LCG_MULTIPLIER = 1664525u;
constexpr uint32_t K_LCG_INCREMENT = 1013904223u;
constexpr uint32_t K_MAZE_SEED_MIX = 7919u;
constexpr size_t K_MAZE_GOAL_MIX = 7;
constexpr size_t K_MAZE_QUERY_MIX = 5;
constexpr int32_t K_DIST_UNREACHED = -1;
constexpr int32_t K_DIST_INFINITY = 1000;

// --- Sealed Fixture ---
constexpr size_t K_FIXTURE_SIDE = 2;
constexpr size_t K_FIXTURE_CELLS = 4;
constexpr size_t K_FIXTURE_START = 0;
constexpr size_t K_FIXTURE_SEALED = 3;
constexpr int32_t K_FIXTURE_REACHABLE = 3;
constexpr int32_t K_FIXTURE_WALLS[K_FIXTURE_CELLS] = {
    K_WALL_NORTH | K_WALL_WEST, K_WALL_NORTH | K_WALL_EAST | K_WALL_SOUTH,
    K_WALL_EAST | K_WALL_SOUTH | K_WALL_WEST, K_WALL_ALL,
};

// --- Op Cycle ---
constexpr size_t K_MAZE_OP_CYCLE = 3;
constexpr size_t K_MAZE_OP_INDEX_PATH_LENGTH = 0;
constexpr size_t K_MAZE_OP_INDEX_REACHABLE_COUNT = 1;
constexpr size_t K_MAZE_OP_INDEX_WALL_COUNT = 2;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;
constexpr int32_t K_INT_TWO = 2;

// --- Size Category & Difficulty ---
constexpr size_t K_MAZE_CATEGORY_SMALL_MAX = 4;
const char* const K_MAZE_CATEGORY_LABEL_SMALL = "small";
const char* const K_MAZE_CATEGORY_LABEL_LARGE = "large";
const char* const K_MAZE_DIFFICULTY_LABEL = "linear_bfs";

// --- Op Labels ---
const char* const K_MAZE_OP_LABEL_PATH_LENGTH = "PATH_LENGTH";
const char* const K_MAZE_OP_LABEL_REACHABLE_COUNT = "REACHABLE_COUNT";
const char* const K_MAZE_OP_LABEL_WALL_COUNT = "WALL_COUNT";

// --- Op Descriptions ---
const char* const K_MAZE_OP_DESC_PATH_LENGTH = "BFS step distance from the start cell to the goal cell";
const char* const K_MAZE_OP_DESC_REACHABLE_COUNT = "cells reachable from the start cell";
const char* const K_MAZE_OP_DESC_WALL_COUNT = "internal walls remaining after carving the spanning tree";

// --- Domain & Category Labels ---
const char* const K_MAZE_DOMAIN_LABEL = "grid_navigation";
const char* const K_MAZE_CATEGORY_LABEL = "perfect_maze";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class MazeOp {
    PATH_LENGTH,
    REACHABLE_COUNT,
    WALL_COUNT,
};

struct MazeCaseSpec {
    std::string name;
    MazeOp op;
    size_t caseNumber;
    size_t side;
    size_t cellCount;
    size_t startCell;
    size_t goalCell;
    size_t queryCell;
    uint32_t seed;
};

struct MazeDerived {
    int32_t pathDistance;
    int32_t reachableCount;
    int32_t openPassages;
    int32_t remainingWalls;
    int32_t queryWallMask;
    int32_t pathViolations;
    int32_t wallAsymmetries;
    int32_t naiveMaxError;
    int32_t maxDistance;
    int32_t fixtureReachable;
    bool allCellsReachable;
    bool spanningTreeHolds;
    bool wallsSymmetric;
    bool pathValid;
    bool matchesNaive;
    bool sealedCellUnreachable;
    bool isSane;
};

struct MazeOutcome {
    int32_t result;
    int32_t walls[K_MAZE_MAX_CELLS];
    int32_t distances[K_MAZE_MAX_CELLS];
    int32_t path[K_MAZE_MAX_CELLS];
    size_t pathLength;
    MazeDerived derived;
};

// === Helpers: Naming & Case Lookup ===

std::string BuildIndexedName(const char* prefix, size_t caseNumber)
{
    std::string suffix = std::to_string(caseNumber);
    if (suffix.size() < static_cast<size_t>(K_CASE_NUMBER_WIDTH)) {
        suffix.insert(0, static_cast<std::string::size_type>(K_CASE_NUMBER_WIDTH - suffix.size()), '0');
    }
    return std::string(prefix) + suffix;
}

size_t GetCaseIndex(void* data)
{
    return static_cast<size_t>(reinterpret_cast<uintptr_t>(data));
}

MazeOp ResolveMazeOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_MAZE_OP_CYCLE;
    if (cycle == K_MAZE_OP_INDEX_PATH_LENGTH) {
        return MazeOp::PATH_LENGTH;
    }
    if (cycle == K_MAZE_OP_INDEX_REACHABLE_COUNT) {
        return MazeOp::REACHABLE_COUNT;
    }
    return MazeOp::WALL_COUNT;
}

MazeCaseSpec GetMazeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    MazeCaseSpec spec;
    spec.name = BuildIndexedName("mazeCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.side = K_MAZE_SIDE_SMALL + caseNumber % K_MAZE_SIDE_CYCLE;
    spec.cellCount = spec.side * spec.side;
    spec.startCell = (caseNumber - K_FIRST_CASE_NUMBER) % spec.cellCount;
    spec.goalCell = (caseNumber * K_MAZE_GOAL_MIX) % spec.cellCount;
    spec.queryCell = (caseNumber * K_MAZE_QUERY_MIX) % spec.cellCount;
    spec.seed = static_cast<uint32_t>(caseNumber) * K_MAZE_SEED_MIX;
    spec.op = ResolveMazeOp(caseNumber);
    return spec;
}

const char* MazeOpLabel(MazeOp op)
{
    if (op == MazeOp::PATH_LENGTH) {
        return K_MAZE_OP_LABEL_PATH_LENGTH;
    }
    if (op == MazeOp::REACHABLE_COUNT) {
        return K_MAZE_OP_LABEL_REACHABLE_COUNT;
    }
    return K_MAZE_OP_LABEL_WALL_COUNT;
}

const char* MazeOpDescription(MazeOp op)
{
    if (op == MazeOp::PATH_LENGTH) {
        return K_MAZE_OP_DESC_PATH_LENGTH;
    }
    if (op == MazeOp::REACHABLE_COUNT) {
        return K_MAZE_OP_DESC_REACHABLE_COUNT;
    }
    return K_MAZE_OP_DESC_WALL_COUNT;
}

// === Helpers: Object Property Setters ===

bool SetNamedInt32(napi_env env, napi_value object, const char* name, int32_t value)
{
    napi_value napiValue = nullptr;
    if (napi_create_int32(env, value, &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

bool SetNamedString(napi_env env, napi_value object, const char* name, const std::string& value)
{
    napi_value napiValue = nullptr;
    if (napi_create_string_utf8(env, value.c_str(), value.size(), &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

bool SetNamedBool(napi_env env, napi_value object, const char* name, bool value)
{
    napi_value napiValue = nullptr;
    if (napi_get_boolean(env, value, &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

napi_value BuildIntArray(napi_env env, const int32_t values[], size_t count)
{
    napi_value array = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, count, &array));
    for (size_t i = 0; i < count; i++) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, values[i], &element));
        NAPI_CALL(env, napi_set_element(env, array, static_cast<uint32_t>(i), element));
    }
    return array;
}

// === Helpers: Maze Generation ===

bool NeighborCell(size_t side, size_t cell, size_t dir, size_t* next)
{
    if (side == 0) {
        return false;
    }
    const int32_t row = static_cast<int32_t>(cell / side) + K_DIR_DR[dir];
    const int32_t col = static_cast<int32_t>(cell % side) + K_DIR_DC[dir];
    if (row < K_INT_ZERO || col < K_INT_ZERO || row >= static_cast<int32_t>(side) ||
        col >= static_cast<int32_t>(side)) {
        return false;
    }
    *next = static_cast<size_t>(row) * side + static_cast<size_t>(col);
    return true;
}

void CarveMaze(const MazeCaseSpec& spec, int32_t walls[])
{
    bool visited[K_MAZE_MAX_CELLS];
    size_t stack[K_MAZE_MAX_CELLS];
    for (size_t i = 0; i < K_MAZE_MAX_CELLS; i++) {
        walls[i] = K_WALL_ALL;
        visited[i] = false;
    }
    size_t depth = 0;
    uint32_t state = spec.seed;
    stack[depth] = spec.startCell;
    depth++;
    visited[spec.startCell] = true;
    while (depth > 0) {
        const size_t cur = stack[depth - K_SIZE_ONE];
        size_t options[K_DIR_COUNT];
        size_t optionCount = 0;
        for (size_t dir = 0; dir < K_DIR_COUNT; dir++) {
            size_t next = 0;
            if (NeighborCell(spec.side, cur, dir, &next) && !visited[next]) {
                options[optionCount] = dir;
                optionCount++;
            }
        }
        if (optionCount == 0) {
            depth--;
            continue;
        }
        state = state * K_LCG_MULTIPLIER + K_LCG_INCREMENT;
        const size_t dir = options[state % optionCount];
        size_t next = 0;
        NeighborCell(spec.side, cur, dir, &next);
        walls[cur] &= ~K_DIR_WALL[dir];
        walls[next] &= ~K_DIR_OPPOSITE[dir];
        visited[next] = true;
        stack[depth] = next;
        depth++;
    }
}

// === Helpers: BFS & Reference Solver ===

void BfsDistances(const int32_t walls[], size_t side, size_t start, int32_t distances[], int32_t parents[])
{
    size_t queue[K_MAZE_MAX_CELLS];
    for (size_t i = 0; i < K_MAZE_MAX_CELLS; i++) {
        distances[i] = K_DIST_UNREACHED;
        parents[i] = K_DIST_UNREACHED;
    }
    size_t head = 0;
    size_t tail = 0;
    distances[start] = K_INT_ZERO;
    queue[tail] = start;
    tail++;
    while (head < tail) {
        const size_t cur = queue[head];
        head++;
        for (size_t dir = 0; dir < K_DIR_COUNT; dir++) {
            size_t next = 0;
            if ((walls[cur] & K_DIR_WALL[dir]) != K_INT_ZERO || !NeighborCell(side, cur, dir, &next)) {
                continue;
            }
            if (distances[next] == K_DIST_UNREACHED) {
                distances[next] = distances[cur] + K_INT_ONE;
                parents[next] = static_cast<int32_t>(cur);
                queue[tail] = next;
                tail++;
            }
        }
    }
}

size_t ExtractPath(const int32_t parents[], size_t start, size_t goal, int32_t path[])
{
    if (goal != start && parents[goal] == K_DIST_UNREACHED) {
        return 0;
    }
    size_t length = 0;
    size_t cursor = goal;
    while (cursor != start && length + K_SIZE_ONE < K_MAZE_MAX_CELLS) {
        path[length] = static_cast<int32_t>(cursor);
        length++;
        cursor = static_cast<size_t>(parents[cursor]);
    }
    path[length] = static_cast<int32_t>(start);
    length++;
    for (size_t i = 0; i < length / static_cast<size_t>(K_INT_TWO); i++) {
        const int32_t swap = path[i];
        path[i] = path[length - K_SIZE_ONE - i];
        path[length - K_SIZE_ONE - i] = swap;
    }
    return length;
}

void RelaxCell(const int32_t walls[], size_t side, size_t cell, int32_t distances[])
{
    for (size_t dir = 0; dir < K_DIR_COUNT; dir++) {
        size_t next = 0;
        if ((walls[cell] & K_DIR_WALL[dir]) != K_INT_ZERO || !NeighborCell(side, cell, dir, &next)) {
            continue;
        }
        if (distances[next] > distances[cell] + K_INT_ONE) {
            distances[next] = distances[cell] + K_INT_ONE;
        }
    }
}

void NaiveDistances(const int32_t walls[], size_t side, size_t start, int32_t distances[])
{
    const size_t cellCount = side * side;
    for (size_t i = 0; i < K_MAZE_MAX_CELLS; i++) {
        distances[i] = K_DIST_INFINITY;
    }
    distances[start] = K_INT_ZERO;
    for (size_t pass = 0; pass < cellCount; pass++) {
        for (size_t cell = 0; cell < cellCount; cell++) {
            RelaxCell(walls, side, cell, distances);
        }
    }
}

// === Helpers: Wall & Path Invariants ===

void ScanWalls(const int32_t walls[], size_t side, int32_t* openPassages, int32_t* asymmetries)
{
    int32_t open = K_INT_ZERO;
    int32_t mismatched = K_INT_ZERO;
    const size_t cellCount = side * side;
    for (size_t cell = 0; cell < cellCount; cell++) {
        for (size_t dir = 0; dir < K_DIR_COUNT; dir++) {
            size_t next = 0;
            if (!NeighborCell(side, cell, dir, &next)) {
                continue;
            }
            const bool openHere = (walls[cell] & K_DIR_WALL[dir]) == K_INT_ZERO;
            const bool openThere = (walls[next] & K_DIR_OPPOSITE[dir]) == K_INT_ZERO;
            if (openHere) {
                open++;
            }
            if (openHere != openThere) {
                mismatched++;
            }
        }
    }
    *openPassages = open / K_INT_TWO;
    *asymmetries = mismatched;
}

int32_t CountPathViolations(const int32_t walls[], size_t side, const int32_t path[], size_t length)
{
    int32_t violations = K_INT_ZERO;
    for (size_t i = 1; i < length; i++) {
        const size_t from = static_cast<size_t>(path[i - K_SIZE_ONE]);
        const size_t to = static_cast<size_t>(path[i]);
        bool linked = false;
        for (size_t dir = 0; dir < K_DIR_COUNT; dir++) {
            size_t next = 0;
            if (NeighborCell(side, from, dir, &next) && next == to &&
                (walls[from] & K_DIR_WALL[dir]) == K_INT_ZERO &&
                (walls[to] & K_DIR_OPPOSITE[dir]) == K_INT_ZERO) {
                linked = true;
            }
        }
        if (!linked) {
            violations++;
        }
    }
    return violations;
}

bool SealedFixtureRejected(int32_t* reachableCount)
{
    int32_t distances[K_MAZE_MAX_CELLS];
    int32_t parents[K_MAZE_MAX_CELLS];
    BfsDistances(K_FIXTURE_WALLS, K_FIXTURE_SIDE, K_FIXTURE_START, distances, parents);
    int32_t reached = K_INT_ZERO;
    for (size_t i = 0; i < K_FIXTURE_CELLS; i++) {
        if (distances[i] != K_DIST_UNREACHED) {
            reached++;
        }
    }
    *reachableCount = reached;
    return distances[K_FIXTURE_SEALED] == K_DIST_UNREACHED && reached == K_FIXTURE_REACHABLE;
}

// === Helpers: Derived Metrics ===

void ComputeMazeSearchMetrics(const MazeCaseSpec& spec, MazeOutcome& outcome)
{
    int32_t parents[K_MAZE_MAX_CELLS];
    int32_t naive[K_MAZE_MAX_CELLS];
    BfsDistances(outcome.walls, spec.side, spec.startCell, outcome.distances, parents);
    outcome.pathLength = ExtractPath(parents, spec.startCell, spec.goalCell, outcome.path);
    NaiveDistances(outcome.walls, spec.side, spec.startCell, naive);
    MazeDerived& derived = outcome.derived;
    derived.pathDistance = outcome.distances[spec.goalCell];
    derived.reachableCount = K_INT_ZERO;
    derived.maxDistance = K_INT_ZERO;
    derived.naiveMaxError = K_INT_ZERO;
    for (size_t i = 0; i < spec.cellCount; i++) {
        if (outcome.distances[i] != K_DIST_UNREACHED) {
            derived.reachableCount++;
            if (outcome.distances[i] > derived.maxDistance) {
                derived.maxDistance = outcome.distances[i];
            }
        }
        const int32_t diff = outcome.distances[i] - naive[i];
        const int32_t magnitude = (diff < K_INT_ZERO) ? -diff : diff;
        if (magnitude > derived.naiveMaxError) {
            derived.naiveMaxError = magnitude;
        }
    }
    ScanWalls(outcome.walls, spec.side, &derived.openPassages, &derived.wallAsymmetries);
    const int32_t internalPairs = static_cast<int32_t>(spec.side * (spec.side - K_SIZE_ONE)) * K_INT_TWO;
    derived.remainingWalls = internalPairs - derived.openPassages;
    derived.queryWallMask = outcome.walls[spec.queryCell];
    derived.pathViolations = CountPathViolations(outcome.walls, spec.side, outcome.path, outcome.pathLength);
    derived.sealedCellUnreachable = SealedFixtureRejected(&derived.fixtureReachable);
}

void FinalizeMazeChecks(const MazeCaseSpec& spec, MazeOutcome& outcome)
{
    MazeDerived& derived = outcome.derived;
    derived.allCellsReachable = derived.reachableCount == static_cast<int32_t>(spec.cellCount);
    derived.spanningTreeHolds = derived.openPassages == static_cast<int32_t>(spec.cellCount) - K_INT_ONE;
    derived.wallsSymmetric = derived.wallAsymmetries == K_INT_ZERO;
    derived.pathValid = derived.pathViolations == K_INT_ZERO &&
        outcome.pathLength == static_cast<size_t>(derived.pathDistance + K_INT_ONE) &&
        outcome.path[0] == static_cast<int32_t>(spec.startCell) &&
        outcome.path[outcome.pathLength - K_SIZE_ONE] == static_cast<int32_t>(spec.goalCell);
    derived.matchesNaive = derived.naiveMaxError == K_INT_ZERO;
    derived.isSane = derived.allCellsReachable && derived.spanningTreeHolds && derived.wallsSymmetric &&
        derived.pathValid && derived.matchesNaive && derived.sealedCellUnreachable;
}

int32_t ResolveMazeResult(MazeOp op, const MazeDerived& derived)
{
    if (op == MazeOp::PATH_LENGTH) {
        return derived.pathDistance;
    }
    if (op == MazeOp::REACHABLE_COUNT) {
        return derived.reachableCount;
    }
    return derived.remainingWalls;
}

MazeOutcome SolveMaze(const MazeCaseSpec& spec)
{
    MazeOutcome outcome;
    CarveMaze(spec, outcome.walls);
    ComputeMazeSearchMetrics(spec, outcome);
    FinalizeMazeChecks(spec, outcome);
    outcome.result = ResolveMazeResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetMazeMetricProperties(napi_env env, napi_value result, const MazeDerived& derived)
{
    SetNamedInt32(env, result, "pathDistance", derived.pathDistance);
    SetNamedInt32(env, result, "reachableCount", derived.reachableCount);
    SetNamedInt32(env, result, "openPassages", derived.openPassages);
    SetNamedInt32(env, result, "remainingWalls", derived.remainingWalls);
    SetNamedInt32(env, result, "queryWallMask", derived.queryWallMask);
    SetNamedInt32(env, result, "pathViolations", derived.pathViolations);
    SetNamedInt32(env, result, "wallAsymmetries", derived.wallAsymmetries);
    SetNamedInt32(env, result, "naiveMaxError", derived.naiveMaxError);
    SetNamedInt32(env, result, "maxDistance", derived.maxDistance);
    SetNamedInt32(env, result, "fixtureReachable", derived.fixtureReachable);
}

void SetMazeCheckProperties(napi_env env, napi_value result, const MazeDerived& derived)
{
    SetNamedBool(env, result, "allCellsReachable", derived.allCellsReachable);
    SetNamedBool(env, result, "spanningTreeHolds", derived.spanningTreeHolds);
    SetNamedBool(env, result, "wallsSymmetric", derived.wallsSymmetric);
    SetNamedBool(env, result, "pathValid", derived.pathValid);
    SetNamedBool(env, result, "matchesNaive", derived.matchesNaive);
    SetNamedBool(env, result, "sealedCellUnreachable", derived.sealedCellUnreachable);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

void SetMazeHeaderProperties(napi_env env, napi_value result, const MazeCaseSpec& spec, const MazeOutcome& outcome)
{
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_MAZE_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_MAZE_DOMAIN_LABEL);
    SetNamedString(env, result, "op", MazeOpLabel(spec.op));
    SetNamedString(env, result, "description", MazeOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "side", static_cast<int32_t>(spec.side));
    SetNamedInt32(env, result, "startCell", static_cast<int32_t>(spec.startCell));
    SetNamedInt32(env, result, "goalCell", static_cast<int32_t>(spec.goalCell));
    SetNamedInt32(env, result, "queryCell", static_cast<int32_t>(spec.queryCell));
    SetNamedInt32(env, result, "pathLength", static_cast<int32_t>(outcome.pathLength));
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.side <= K_MAZE_CATEGORY_SMALL_MAX)
        ? K_MAZE_CATEGORY_LABEL_SMALL : K_MAZE_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_MAZE_DIFFICULTY_LABEL);
}

bool SetMazeArrayProperty(napi_env env, napi_value result, const char* name, const int32_t values[], size_t size)
{
    napi_value array = BuildIntArray(env, values, size);
    if (array == nullptr) {
        return false;
    }
    return napi_set_named_property(env, result, name, array) == napi_ok;
}

bool SetMazeArrayProperties(napi_env env, napi_value result, const MazeCaseSpec& spec, const MazeOutcome& outcome)
{
    if (!SetMazeArrayProperty(env, result, "walls", outcome.walls, spec.cellCount)) {
        return false;
    }
    if (!SetMazeArrayProperty(env, result, "distances", outcome.distances, spec.cellCount)) {
        return false;
    }
    return SetMazeArrayProperty(env, result, "path", outcome.path, outcome.pathLength);
}

napi_value BuildMazeResult(napi_env env, const MazeCaseSpec& spec, const MazeOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetMazeHeaderProperties(env, result, spec, outcome);
    SetMazeMetricProperties(env, result, outcome.derived);
    SetMazeCheckProperties(env, result, outcome.derived);
    SetMazeArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunMazeCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_MAZE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid maze case");
        return nullptr;
    }
    const auto spec = GetMazeCaseSpec(caseIndex);
    const MazeOutcome outcome = SolveMaze(spec);
    return BuildMazeResult(env, spec, outcome);
}

}  // namespace

static napi_value InitMazeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_MAZE_CASE_COUNT);
    exportNames.reserve(K_MAZE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_MAZE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testMazeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunMazeCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_mazeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitMazeSuite,
    .nm_modname = "maze_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterMazeSuiteModule(void)
{
    napi_module_register(&g_mazeSuiteModule);
}
