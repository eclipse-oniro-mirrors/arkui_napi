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

// This suite builds deterministic 9x9 sudoku puzzles from the standard base
// pattern with digit remapping and band shuffles, then solves them with a
// bitmask MRV backtracker bounded by an explicit node budget. Every case
// cross-checks conflicts, clue preservation, unit permutations and candidate
// counts against independent scans. Every fourth case corrupts one clue, and
// the solver must reject that invalid puzzle without searching (negative path).

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_SUDOKU_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Grid Layout ---
constexpr size_t K_SUDOKU_SIDE = 9;
constexpr size_t K_SUDOKU_BOX = 3;
constexpr size_t K_SUDOKU_CELLS = 81;
constexpr size_t K_SIZE_ONE = 1;
constexpr size_t K_SUDOKU_UNIT_COUNT = 27;
constexpr size_t K_SUDOKU_UNITS_PER_CELL = 3;
constexpr size_t K_SUDOKU_UNIT_BOX_BASE = 18;
constexpr int32_t K_DIGIT_COUNT = 9;
constexpr int32_t K_EMPTY_CELL = 0;
constexpr int32_t K_FULL_MASK = 0x1FF;
constexpr int32_t K_GRID_DIGIT_SUM = 405;
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;

// --- Puzzle Generation ---
constexpr size_t K_REMAP_STEP = 2;
constexpr size_t K_COL_SHUFFLE_MIX = 2;
constexpr size_t K_CLUE_MODULUS = 9;
constexpr size_t K_CLUE_KEEP_THRESHOLD = 4;
constexpr size_t K_CLUE_MIX = 5;
constexpr size_t K_CLUE_CASE_MIX = 2;
constexpr size_t K_CORRUPT_CYCLE = 4;
constexpr size_t K_QUERY_STEP = 7;

// --- Solver Limits ---
constexpr int32_t K_SUDOKU_NODE_BUDGET = 200000;
constexpr int32_t K_RECHECK_NODES_SOLVED = 1;

// --- Op Cycle ---
constexpr size_t K_SUDOKU_OP_CYCLE = 3;
constexpr size_t K_SUDOKU_OP_INDEX_CONFLICT_COUNT = 0;
constexpr size_t K_SUDOKU_OP_INDEX_SOLVED = 1;
constexpr size_t K_SUDOKU_OP_INDEX_CANDIDATE_COUNT = 2;

// --- Op Labels & Descriptions ---
const char* const K_SUDOKU_OP_LABEL_CONFLICT_COUNT = "CONFLICT_COUNT";
const char* const K_SUDOKU_OP_LABEL_SOLVED = "SOLVED";
const char* const K_SUDOKU_OP_LABEL_CANDIDATE_COUNT = "CANDIDATE_COUNT";
const char* const K_SUDOKU_OP_DESC_CONFLICT_COUNT = "duplicate-clue conflicts detected in the puzzle";
const char* const K_SUDOKU_OP_DESC_SOLVED = "whether the backtracking solver completed the grid";
const char* const K_SUDOKU_OP_DESC_CANDIDATE_COUNT = "legal digit candidates at the query empty cell";

// --- Domain & Category Labels ---
const char* const K_SUDOKU_DOMAIN_LABEL = "constraint_grid";
const char* const K_SUDOKU_CATEGORY_LABEL = "sudoku_solver";
const char* const K_SUDOKU_DIFFICULTY_LABEL = "bounded_backtracking";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class SudokuOp {
    CONFLICT_COUNT,
    SOLVED,
    CANDIDATE_COUNT,
};

struct SudokuCaseSpec {
    std::string name;
    SudokuOp op;
    size_t caseNumber;
    bool corrupted;
};

struct SudokuSolverState {
    int32_t grid[K_SUDOKU_CELLS];
    int32_t rowMask[K_SUDOKU_SIDE];
    int32_t colMask[K_SUDOKU_SIDE];
    int32_t boxMask[K_SUDOKU_SIDE];
    int32_t nodesUsed;
    bool solved;
};

struct SudokuDerived {
    int32_t clueCount;
    int32_t conflictCount;
    int32_t solutionConflicts;
    int32_t nodesUsed;
    int32_t candidateCount;
    int32_t naiveCandidateCount;
    int32_t digitSum;
    bool solved;
    bool conflictCountAsExpected;
    bool solverDecisionCorrect;
    bool cluesPreserved;
    bool solutionValid;
    bool permutationsHold;
    bool candidateCountMatchesNaive;
    bool nodeBudgetRespected;
    bool revalidationIdempotent;
    bool isSane;
};

struct SudokuOutcome {
    int32_t result;
    size_t queryCell;
    int32_t puzzle[K_SUDOKU_CELLS];
    int32_t grid[K_SUDOKU_CELLS];
    SudokuDerived derived;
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

SudokuOp ResolveSudokuOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_SUDOKU_OP_CYCLE;
    if (cycle == K_SUDOKU_OP_INDEX_CONFLICT_COUNT) {
        return SudokuOp::CONFLICT_COUNT;
    }
    if (cycle == K_SUDOKU_OP_INDEX_SOLVED) {
        return SudokuOp::SOLVED;
    }
    return SudokuOp::CANDIDATE_COUNT;
}

SudokuCaseSpec GetSudokuCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    SudokuCaseSpec spec;
    spec.name = BuildIndexedName("sudokuCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.op = ResolveSudokuOp(caseNumber);
    spec.corrupted = (caseNumber % K_CORRUPT_CYCLE) == 0;
    return spec;
}

const char* SudokuOpLabel(SudokuOp op)
{
    if (op == SudokuOp::CONFLICT_COUNT) {
        return K_SUDOKU_OP_LABEL_CONFLICT_COUNT;
    }
    if (op == SudokuOp::SOLVED) {
        return K_SUDOKU_OP_LABEL_SOLVED;
    }
    return K_SUDOKU_OP_LABEL_CANDIDATE_COUNT;
}

const char* SudokuOpDescription(SudokuOp op)
{
    if (op == SudokuOp::CONFLICT_COUNT) {
        return K_SUDOKU_OP_DESC_CONFLICT_COUNT;
    }
    if (op == SudokuOp::SOLVED) {
        return K_SUDOKU_OP_DESC_SOLVED;
    }
    return K_SUDOKU_OP_DESC_CANDIDATE_COUNT;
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

// === Helpers: Puzzle Generation ===

size_t BoxIndexOf(size_t cell)
{
    const size_t row = cell / K_SUDOKU_SIDE;
    const size_t col = cell % K_SUDOKU_SIDE;
    return (row / K_SUDOKU_BOX) * K_SUDOKU_BOX + col / K_SUDOKU_BOX;
}

void BuildCompleteGrid(size_t caseNumber, int32_t grid[])
{
    for (size_t i = 0; i < K_SUDOKU_CELLS; i++) {
        grid[i] = K_EMPTY_CELL;
    }
    for (size_t row = 0; row < K_SUDOKU_SIDE; row++) {
        for (size_t col = 0; col < K_SUDOKU_SIDE; col++) {
            const size_t base = (K_SUDOKU_BOX * (row % K_SUDOKU_BOX) + row / K_SUDOKU_BOX + col) % K_SUDOKU_SIDE;
            const size_t digit = (base + caseNumber * K_REMAP_STEP) % K_SUDOKU_SIDE;
            const size_t rowShift = (row % K_SUDOKU_BOX + caseNumber + row / K_SUDOKU_BOX) % K_SUDOKU_BOX;
            const size_t colShift =
                (col % K_SUDOKU_BOX + caseNumber * K_COL_SHUFFLE_MIX + col / K_SUDOKU_BOX) % K_SUDOKU_BOX;
            const size_t dstRow = (row / K_SUDOKU_BOX) * K_SUDOKU_BOX + rowShift;
            const size_t dstCol = (col / K_SUDOKU_BOX) * K_SUDOKU_BOX + colShift;
            grid[dstRow * K_SUDOKU_SIDE + dstCol] = static_cast<int32_t>(digit) + K_INT_ONE;
        }
    }
}

void CorruptPuzzle(int32_t puzzle[])
{
    for (size_t row = 0; row < K_SUDOKU_SIDE; row++) {
        size_t first = K_SUDOKU_CELLS;
        for (size_t col = 0; col < K_SUDOKU_SIDE; col++) {
            const size_t cell = row * K_SUDOKU_SIDE + col;
            if (puzzle[cell] == K_EMPTY_CELL) {
                continue;
            }
            if (first != K_SUDOKU_CELLS) {
                puzzle[cell] = puzzle[first];
                return;
            }
            first = cell;
        }
    }
}

void MakePuzzle(const SudokuCaseSpec& spec, const int32_t complete[], SudokuOutcome& outcome)
{
    outcome.derived.clueCount = K_INT_ZERO;
    for (size_t i = 0; i < K_SUDOKU_CELLS; i++) {
        const size_t mixed = (i * K_CLUE_MIX + spec.caseNumber * K_CLUE_CASE_MIX) % K_CLUE_MODULUS;
        outcome.puzzle[i] = (mixed < K_CLUE_KEEP_THRESHOLD) ? complete[i] : K_EMPTY_CELL;
        if (outcome.puzzle[i] != K_EMPTY_CELL) {
            outcome.derived.clueCount++;
        }
    }
    if (spec.corrupted) {
        CorruptPuzzle(outcome.puzzle);
    }
    size_t probe = (spec.caseNumber * K_QUERY_STEP) % K_SUDOKU_CELLS;
    for (size_t i = 0; i < K_SUDOKU_CELLS; i++) {
        if (outcome.puzzle[probe] == K_EMPTY_CELL) {
            break;
        }
        probe = (probe + K_SIZE_ONE) % K_SUDOKU_CELLS;
    }
    outcome.queryCell = probe;
}

// === Helpers: Validation & Candidates ===

int32_t CountConflicts(const int32_t grid[])
{
    int32_t seen[K_SUDOKU_UNIT_COUNT];
    for (size_t i = 0; i < K_SUDOKU_UNIT_COUNT; i++) {
        seen[i] = K_INT_ZERO;
    }
    int32_t conflicts = K_INT_ZERO;
    for (size_t cell = 0; cell < K_SUDOKU_CELLS; cell++) {
        if (grid[cell] == K_EMPTY_CELL) {
            continue;
        }
        const int32_t bit = K_INT_ONE << (grid[cell] - K_INT_ONE);
        const size_t units[K_SUDOKU_UNITS_PER_CELL] = {
            cell / K_SUDOKU_SIDE, K_SUDOKU_SIDE + cell % K_SUDOKU_SIDE, K_SUDOKU_UNIT_BOX_BASE + BoxIndexOf(cell),
        };
        for (size_t u = 0; u < K_SUDOKU_UNITS_PER_CELL; u++) {
            conflicts += ((seen[units[u]] & bit) != K_INT_ZERO) ? K_INT_ONE : K_INT_ZERO;
            seen[units[u]] |= bit;
        }
    }
    return conflicts;
}

int32_t Popcount32(int32_t value)
{
    int32_t count = K_INT_ZERO;
    int32_t remaining = value;
    while (remaining != K_INT_ZERO) {
        remaining &= remaining - K_INT_ONE;
        count++;
    }
    return count;
}

int32_t NaiveCandidateCount(const int32_t grid[], size_t cell)
{
    const size_t row = cell / K_SUDOKU_SIDE;
    const size_t col = cell % K_SUDOKU_SIDE;
    int32_t seen = K_INT_ZERO;
    for (size_t i = 0; i < K_SUDOKU_SIDE; i++) {
        const int32_t rowValue = grid[row * K_SUDOKU_SIDE + i];
        const int32_t colValue = grid[i * K_SUDOKU_SIDE + col];
        seen |= (rowValue != K_EMPTY_CELL) ? (K_INT_ONE << (rowValue - K_INT_ONE)) : K_INT_ZERO;
        seen |= (colValue != K_EMPTY_CELL) ? (K_INT_ONE << (colValue - K_INT_ONE)) : K_INT_ZERO;
    }
    const size_t boxRow = (row / K_SUDOKU_BOX) * K_SUDOKU_BOX;
    const size_t boxCol = (col / K_SUDOKU_BOX) * K_SUDOKU_BOX;
    for (size_t k = 0; k < K_SUDOKU_SIDE; k++) {
        const int32_t value = grid[(boxRow + k / K_SUDOKU_BOX) * K_SUDOKU_SIDE + boxCol + k % K_SUDOKU_BOX];
        seen |= (value != K_EMPTY_CELL) ? (K_INT_ONE << (value - K_INT_ONE)) : K_INT_ZERO;
    }
    return Popcount32(K_FULL_MASK & ~seen);
}

// === Helpers: Backtracking Solver ===

void ApplyDigit(SudokuSolverState& state, size_t cell, int32_t digit, bool place)
{
    const int32_t bit = K_INT_ONE << (digit - K_INT_ONE);
    const size_t row = cell / K_SUDOKU_SIDE;
    const size_t col = cell % K_SUDOKU_SIDE;
    const size_t box = BoxIndexOf(cell);
    if (place) {
        state.grid[cell] = digit;
        state.rowMask[row] |= bit;
        state.colMask[col] |= bit;
        state.boxMask[box] |= bit;
    } else {
        state.grid[cell] = K_EMPTY_CELL;
        state.rowMask[row] &= ~bit;
        state.colMask[col] &= ~bit;
        state.boxMask[box] &= ~bit;
    }
}

void InitSolver(const int32_t puzzle[], SudokuSolverState& state)
{
    state.nodesUsed = K_INT_ZERO;
    state.solved = false;
    for (size_t i = 0; i < K_SUDOKU_SIDE; i++) {
        state.rowMask[i] = K_INT_ZERO;
        state.colMask[i] = K_INT_ZERO;
        state.boxMask[i] = K_INT_ZERO;
    }
    for (size_t cell = 0; cell < K_SUDOKU_CELLS; cell++) {
        state.grid[cell] = K_EMPTY_CELL;
        if (puzzle[cell] != K_EMPTY_CELL) {
            ApplyDigit(state, cell, puzzle[cell], true);
        }
    }
}

int32_t CandidateMask(const SudokuSolverState& state, size_t cell)
{
    const int32_t used = state.rowMask[cell / K_SUDOKU_SIDE] | state.colMask[cell % K_SUDOKU_SIDE] |
        state.boxMask[BoxIndexOf(cell)];
    return K_FULL_MASK & ~used;
}

bool SolveRecursive(SudokuSolverState& state)
{
    if (state.nodesUsed >= K_SUDOKU_NODE_BUDGET) {
        return false;
    }
    state.nodesUsed++;
    size_t best = K_SUDOKU_CELLS;
    int32_t bestCount = K_DIGIT_COUNT + K_INT_ONE;
    int32_t mask = K_INT_ZERO;
    for (size_t cell = 0; cell < K_SUDOKU_CELLS; cell++) {
        if (state.grid[cell] != K_EMPTY_CELL) {
            continue;
        }
        const int32_t candidates = CandidateMask(state, cell);
        const int32_t count = Popcount32(candidates);
        if (count < bestCount) {
            best = cell;
            bestCount = count;
            mask = candidates;
        }
    }
    if (best == K_SUDOKU_CELLS) {
        state.solved = true;
        return true;
    }
    for (int32_t digit = K_INT_ONE; digit <= K_DIGIT_COUNT; digit++) {
        if ((mask & (K_INT_ONE << (digit - K_INT_ONE))) == K_INT_ZERO) {
            continue;
        }
        ApplyDigit(state, best, digit, true);
        if (SolveRecursive(state)) {
            return true;
        }
        ApplyDigit(state, best, digit, false);
    }
    return false;
}

void RunSolver(const int32_t puzzle[], SudokuSolverState& state)
{
    if (CountConflicts(puzzle) == K_INT_ZERO) {
        SolveRecursive(state);
    }
}

// === Helpers: Derived Metrics ===

void ComputeSudokuMetrics(const SudokuCaseSpec& spec, const SudokuSolverState& state, SudokuOutcome& outcome)
{
    SudokuDerived& derived = outcome.derived;
    derived.solved = state.solved;
    derived.nodesUsed = state.nodesUsed;
    derived.digitSum = K_INT_ZERO;
    derived.cluesPreserved = true;
    for (size_t i = 0; i < K_SUDOKU_CELLS; i++) {
        outcome.grid[i] = state.grid[i];
        derived.digitSum += state.grid[i];
        if (outcome.puzzle[i] != K_EMPTY_CELL && state.grid[i] != outcome.puzzle[i]) {
            derived.cluesPreserved = false;
        }
    }
    derived.conflictCount = CountConflicts(outcome.puzzle);
    derived.solutionConflicts = CountConflicts(outcome.grid);
    derived.naiveCandidateCount = NaiveCandidateCount(outcome.puzzle, outcome.queryCell);
    derived.permutationsHold = true;
    if (state.solved) {
        for (size_t i = 0; i < K_SUDOKU_SIDE; i++) {
            if (state.rowMask[i] != K_FULL_MASK || state.colMask[i] != K_FULL_MASK ||
                state.boxMask[i] != K_FULL_MASK) {
                derived.permutationsHold = false;
            }
        }
    }
    derived.conflictCountAsExpected = spec.corrupted ? derived.conflictCount > K_INT_ZERO
        : derived.conflictCount == K_INT_ZERO;
    derived.solverDecisionCorrect = derived.solved != spec.corrupted;
    derived.solutionValid = !derived.solved ||
        (derived.solutionConflicts == K_INT_ZERO && derived.digitSum == K_GRID_DIGIT_SUM);
}

void ComputeSudokuRevalidation(SudokuOutcome& outcome)
{
    SudokuDerived& derived = outcome.derived;
    SudokuSolverState probe;
    InitSolver(outcome.grid, probe);
    RunSolver(outcome.grid, probe);
    const int32_t expectedNodes = derived.solved ? K_RECHECK_NODES_SOLVED : K_INT_ZERO;
    derived.revalidationIdempotent = probe.solved == derived.solved && probe.nodesUsed == expectedNodes;
    for (size_t i = 0; i < K_SUDOKU_CELLS; i++) {
        if (probe.grid[i] != outcome.grid[i]) {
            derived.revalidationIdempotent = false;
        }
    }
}

void FinalizeSudokuChecks(SudokuDerived& derived)
{
    derived.candidateCountMatchesNaive = derived.candidateCount == derived.naiveCandidateCount;
    derived.nodeBudgetRespected = derived.nodesUsed <= K_SUDOKU_NODE_BUDGET;
    derived.isSane = derived.conflictCountAsExpected && derived.solverDecisionCorrect && derived.cluesPreserved &&
        derived.solutionValid && derived.permutationsHold && derived.candidateCountMatchesNaive &&
        derived.nodeBudgetRespected && derived.revalidationIdempotent;
}

int32_t ResolveSudokuResult(SudokuOp op, const SudokuDerived& derived)
{
    if (op == SudokuOp::CONFLICT_COUNT) {
        return derived.conflictCount;
    }
    if (op == SudokuOp::SOLVED) {
        return derived.solved ? K_INT_ONE : K_INT_ZERO;
    }
    return derived.candidateCount;
}

SudokuOutcome SolveSudoku(const SudokuCaseSpec& spec)
{
    SudokuOutcome outcome;
    int32_t complete[K_SUDOKU_CELLS];
    BuildCompleteGrid(spec.caseNumber, complete);
    MakePuzzle(spec, complete, outcome);
    SudokuSolverState state;
    InitSolver(outcome.puzzle, state);
    outcome.derived.candidateCount = Popcount32(CandidateMask(state, outcome.queryCell));
    RunSolver(outcome.puzzle, state);
    ComputeSudokuMetrics(spec, state, outcome);
    ComputeSudokuRevalidation(outcome);
    FinalizeSudokuChecks(outcome.derived);
    outcome.result = ResolveSudokuResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetSudokuMetricProperties(napi_env env, napi_value result, const SudokuDerived& derived)
{
    SetNamedInt32(env, result, "clueCount", derived.clueCount);
    SetNamedInt32(env, result, "conflictCount", derived.conflictCount);
    SetNamedInt32(env, result, "solutionConflicts", derived.solutionConflicts);
    SetNamedInt32(env, result, "nodesUsed", derived.nodesUsed);
    SetNamedInt32(env, result, "candidateCount", derived.candidateCount);
    SetNamedInt32(env, result, "naiveCandidateCount", derived.naiveCandidateCount);
    SetNamedInt32(env, result, "digitSum", derived.digitSum);
}

void SetSudokuCheckProperties(napi_env env, napi_value result, const SudokuDerived& derived)
{
    SetNamedBool(env, result, "solved", derived.solved);
    SetNamedBool(env, result, "conflictCountAsExpected", derived.conflictCountAsExpected);
    SetNamedBool(env, result, "solverDecisionCorrect", derived.solverDecisionCorrect);
    SetNamedBool(env, result, "cluesPreserved", derived.cluesPreserved);
    SetNamedBool(env, result, "solutionValid", derived.solutionValid);
    SetNamedBool(env, result, "permutationsHold", derived.permutationsHold);
    SetNamedBool(env, result, "candidateCountMatchesNaive", derived.candidateCountMatchesNaive);
    SetNamedBool(env, result, "nodeBudgetRespected", derived.nodeBudgetRespected);
    SetNamedBool(env, result, "revalidationIdempotent", derived.revalidationIdempotent);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

void SetSudokuHeaderProperties(napi_env env, napi_value result, const SudokuCaseSpec& spec,
    const SudokuOutcome& outcome)
{
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_SUDOKU_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_SUDOKU_DOMAIN_LABEL);
    SetNamedString(env, result, "op", SudokuOpLabel(spec.op));
    SetNamedString(env, result, "description", SudokuOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "queryCell", static_cast<int32_t>(outcome.queryCell));
    SetNamedInt32(env, result, "result", outcome.result);
    SetNamedBool(env, result, "corrupted", spec.corrupted);
    SetNamedString(env, result, "difficultyLabel", K_SUDOKU_DIFFICULTY_LABEL);
}

bool SetSudokuArrayProperty(napi_env env, napi_value result, const char* name, const int32_t values[], size_t size)
{
    napi_value array = BuildIntArray(env, values, size);
    if (array == nullptr) {
        return false;
    }
    return napi_set_named_property(env, result, name, array) == napi_ok;
}

napi_value BuildSudokuResult(napi_env env, const SudokuCaseSpec& spec, const SudokuOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetSudokuHeaderProperties(env, result, spec, outcome);
    SetSudokuMetricProperties(env, result, outcome.derived);
    SetSudokuCheckProperties(env, result, outcome.derived);
    SetSudokuArrayProperty(env, result, "puzzle", outcome.puzzle, K_SUDOKU_CELLS);
    SetSudokuArrayProperty(env, result, "grid", outcome.grid, K_SUDOKU_CELLS);
    return result;
}

// === Test Entry ===

static napi_value RunSudokuCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_SUDOKU_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid sudoku case");
        return nullptr;
    }
    const auto spec = GetSudokuCaseSpec(caseIndex);
    const SudokuOutcome outcome = SolveSudoku(spec);
    return BuildSudokuResult(env, spec, outcome);
}

}  // namespace

static napi_value InitSudokuSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_SUDOKU_CASE_COUNT);
    exportNames.reserve(K_SUDOKU_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_SUDOKU_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testSudokuCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunSudokuCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_sudokuSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitSudokuSuite,
    .nm_modname = "sudoku_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterSudokuSuiteModule(void)
{
    napi_module_register(&g_sudokuSuiteModule);
}
