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

// This suite exercises a sparse table answering range minimum queries in
// constant time by combining two overlapping power-of-two blocks. Overlap is
// only sound because minimum is idempotent, so each case also cross-checks a
// disjoint greedy block decomposition, verifies every stored block against a
// naive scan, and validates the floor-log table independently.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_SPARSE_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Table Shape ---
constexpr size_t K_SPARSE_MAX_SIZE = 32;
constexpr size_t K_SPARSE_MAX_LOG = 6;
constexpr size_t K_SPARSE_SIZE_CYCLE = 3;
constexpr size_t K_SPARSE_SIZE_SMALL = 8;
constexpr size_t K_SPARSE_SIZE_MEDIUM = 16;
constexpr size_t K_SPARSE_SIZE_LARGE = 32;
constexpr size_t K_SPARSE_SIZE_INDEX_SMALL = 0;
constexpr size_t K_SPARSE_SIZE_INDEX_MEDIUM = 1;
constexpr size_t K_SPARSE_LEVEL_BASE = 1;
constexpr size_t K_SPARSE_TWO = 2;

// --- Op Cycle ---
constexpr size_t K_SPARSE_OP_CYCLE = 3;
constexpr size_t K_SPARSE_OP_INDEX_MIN = 0;
constexpr size_t K_SPARSE_OP_INDEX_LEVEL = 1;
constexpr size_t K_SPARSE_OP_INDEX_BLOCK = 2;

// --- Value Generation ---
constexpr size_t K_VALUE_STEP = 7;
constexpr size_t K_VALUE_CASE_MIX = 43;
constexpr size_t K_VALUE_MODULUS = 61;
constexpr int32_t K_VALUE_OFFSET = 30;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;
constexpr int32_t K_INT32_MAX = 0x7FFFFFFF;

// --- Size Category ---
constexpr size_t K_SPARSE_CATEGORY_SMALL_MAX = 8;
const char* const K_SPARSE_CATEGORY_LABEL_SMALL = "small";
const char* const K_SPARSE_CATEGORY_LABEL_LARGE = "large";
const char* const K_SPARSE_DIFFICULTY_LABEL = "constant_time_idempotent_rmq";

// --- Op Labels ---
const char* const K_SPARSE_OP_LABEL_MIN = "RANGE_MIN";
const char* const K_SPARSE_OP_LABEL_LEVEL = "LOG_LEVEL";
const char* const K_SPARSE_OP_LABEL_BLOCK = "BLOCK_MIN";

// --- Op Descriptions ---
const char* const K_SPARSE_OP_DESC_MIN = "minimum over the query range via two overlapping blocks";
const char* const K_SPARSE_OP_DESC_LEVEL = "floor log2 of the query range length";
const char* const K_SPARSE_OP_DESC_BLOCK = "stored minimum of the power-of-two block at the query start";

// --- Domain & Category Labels ---
const char* const K_SPARSE_DOMAIN_LABEL = "range_structure";
const char* const K_SPARSE_CATEGORY_LABEL = "sparse_table";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class SparseOp {
    RANGE_MIN,
    LOG_LEVEL,
    BLOCK_MIN,
};

struct SparseTable {
    size_t size;
    size_t levelCount;
    int32_t table[K_SPARSE_MAX_LOG][K_SPARSE_MAX_SIZE];
    size_t logTable[K_SPARSE_MAX_SIZE + 1];
};

struct SparseCaseSpec {
    std::string name;
    SparseOp op;
    size_t caseNumber;
    size_t size;
    size_t queryLo;
    size_t queryHi;
    int32_t values[K_SPARSE_MAX_SIZE];
};

struct SparseDerived {
    int32_t rangeMin;
    int32_t naiveMin;
    int32_t greedyMin;
    int32_t blockMin;
    int32_t secondBlockMin;
    int32_t minMaxError;
    int32_t tableMaxError;
    int32_t greedyMaxError;
    int32_t logMaxError;
    int32_t rebuildMaxError;
    size_t logLevel;
    size_t blockLength;
    size_t overlapLength;
    size_t secondBlockStart;
    size_t queryRangeCount;
    bool matchesNaive;
    bool allRangesMatch;
    bool tableMatchesNaive;
    bool greedyMatches;
    bool logTableMatches;
    bool rebuildStable;
    bool invertedRangeRejected;
    bool outOfBoundsRejected;
    bool isSane;
};

struct SparseOutcome {
    int32_t result;
    SparseTable table;
    SparseDerived derived;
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

size_t ResolveSparseSize(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_SPARSE_SIZE_CYCLE;
    if (cycle == K_SPARSE_SIZE_INDEX_SMALL) {
        return K_SPARSE_SIZE_SMALL;
    }
    if (cycle == K_SPARSE_SIZE_INDEX_MEDIUM) {
        return K_SPARSE_SIZE_MEDIUM;
    }
    return K_SPARSE_SIZE_LARGE;
}

SparseOp ResolveSparseOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_SPARSE_OP_CYCLE;
    if (cycle == K_SPARSE_OP_INDEX_MIN) {
        return SparseOp::RANGE_MIN;
    }
    if (cycle == K_SPARSE_OP_INDEX_LEVEL) {
        return SparseOp::LOG_LEVEL;
    }
    return SparseOp::BLOCK_MIN;
}

SparseCaseSpec GetSparseCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    SparseCaseSpec spec;
    spec.name = BuildIndexedName("sparseCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.size = ResolveSparseSize(caseNumber);
    spec.queryLo = (caseNumber - K_FIRST_CASE_NUMBER) % spec.size;
    spec.queryHi = (spec.queryLo + caseNumber) % spec.size;
    if (spec.queryHi < spec.queryLo) {
        const size_t held = spec.queryLo;
        spec.queryLo = spec.queryHi;
        spec.queryHi = held;
    }
    spec.op = ResolveSparseOp(caseNumber);
    for (size_t i = 0; i < K_SPARSE_MAX_SIZE; i++) {
        spec.values[i] = K_INT_ZERO;
    }
    for (size_t i = 0; i < spec.size; i++) {
        const size_t mixed = i * K_VALUE_STEP + caseNumber * K_VALUE_CASE_MIX;
        spec.values[i] = static_cast<int32_t>(mixed % K_VALUE_MODULUS) - K_VALUE_OFFSET;
    }
    return spec;
}

const char* SparseOpLabel(SparseOp op)
{
    if (op == SparseOp::RANGE_MIN) {
        return K_SPARSE_OP_LABEL_MIN;
    }
    if (op == SparseOp::LOG_LEVEL) {
        return K_SPARSE_OP_LABEL_LEVEL;
    }
    return K_SPARSE_OP_LABEL_BLOCK;
}

const char* SparseOpDescription(SparseOp op)
{
    if (op == SparseOp::RANGE_MIN) {
        return K_SPARSE_OP_DESC_MIN;
    }
    if (op == SparseOp::LOG_LEVEL) {
        return K_SPARSE_OP_DESC_LEVEL;
    }
    return K_SPARSE_OP_DESC_BLOCK;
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

napi_value BuildSizeArray(napi_env env, const size_t values[], size_t count)
{
    napi_value array = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, count, &array));
    for (size_t i = 0; i < count; i++) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, static_cast<int32_t>(values[i]), &element));
        NAPI_CALL(env, napi_set_element(env, array, static_cast<uint32_t>(i), element));
    }
    return array;
}

// === Helpers: Integer Arithmetic ===

int32_t Min32(int32_t left, int32_t right)
{
    return (left < right) ? left : right;
}

int32_t Abs32(int32_t value)
{
    return (value < K_INT_ZERO) ? -value : value;
}

int32_t MaxError(int32_t current, int32_t diff)
{
    const int32_t absDiff = Abs32(diff);
    return (absDiff > current) ? absDiff : current;
}

size_t Pow2(size_t exponent)
{
    size_t value = K_SPARSE_LEVEL_BASE;
    for (size_t i = 0; i < exponent; i++) {
        value *= K_SPARSE_TWO;
    }
    return value;
}

size_t FloorLog2(size_t value)
{
    size_t level = 0;
    size_t remaining = value;
    while (remaining > K_SPARSE_LEVEL_BASE) {
        remaining /= K_SPARSE_TWO;
        level++;
    }
    return level;
}

// === Helpers: Sparse Table Construction ===

void SparseReset(SparseTable& table, size_t size)
{
    table.size = size;
    table.levelCount = FloorLog2(size) + K_SPARSE_LEVEL_BASE;
    for (size_t k = 0; k < K_SPARSE_MAX_LOG; k++) {
        for (size_t i = 0; i < K_SPARSE_MAX_SIZE; i++) {
            table.table[k][i] = K_INT32_MAX;
        }
    }
    for (size_t i = 0; i <= K_SPARSE_MAX_SIZE; i++) {
        table.logTable[i] = 0;
    }
}

void BuildLogTable(SparseTable& table)
{
    for (size_t len = K_SPARSE_LEVEL_BASE; len <= table.size; len++) {
        table.logTable[len] = FloorLog2(len);
    }
}

void BuildSparseTable(SparseTable& table, const int32_t values[], size_t size)
{
    SparseReset(table, size);
    BuildLogTable(table);
    for (size_t i = 0; i < table.size; i++) {
        table.table[0][i] = values[i];
    }
    for (size_t k = K_SPARSE_LEVEL_BASE; k < table.levelCount; k++) {
        const size_t half = Pow2(k - K_SPARSE_LEVEL_BASE);
        const size_t span = Pow2(k);
        for (size_t i = 0; i + span <= table.size; i++) {
            table.table[k][i] = Min32(table.table[k - K_SPARSE_LEVEL_BASE][i],
                table.table[k - K_SPARSE_LEVEL_BASE][i + half]);
        }
    }
}

int32_t SparseQueryMin(const SparseTable& table, size_t lo, size_t hi)
{
    const size_t len = hi - lo + K_SPARSE_LEVEL_BASE;
    const size_t k = table.logTable[len];
    const size_t span = Pow2(k);
    return Min32(table.table[k][lo], table.table[k][hi - span + K_SPARSE_LEVEL_BASE]);
}

bool SparseRangeMin(const SparseTable& table, size_t lo, size_t hi, int32_t* out)
{
    if (lo > hi || hi >= table.size) {
        return false;
    }
    *out = SparseQueryMin(table, lo, hi);
    return true;
}

// === Helpers: Naive & Greedy References ===

int32_t NaiveRangeMin(const int32_t values[], size_t lo, size_t hi)
{
    int32_t best = K_INT32_MAX;
    for (size_t i = lo; i <= hi; i++) {
        best = Min32(best, values[i]);
    }
    return best;
}

int32_t GreedyRangeMin(const SparseTable& table, size_t lo, size_t hi)
{
    int32_t best = K_INT32_MAX;
    size_t cursor = lo;
    while (cursor <= hi) {
        const size_t remaining = hi - cursor + K_SPARSE_LEVEL_BASE;
        const size_t k = table.logTable[remaining];
        best = Min32(best, table.table[k][cursor]);
        cursor += Pow2(k);
    }
    return best;
}

void CrossCheckAllRanges(const SparseTable& table, const int32_t values[], SparseDerived& derived)
{
    int32_t overlapWorst = K_INT_ZERO;
    int32_t greedyWorst = K_INT_ZERO;
    size_t ranges = 0;
    for (size_t lo = 0; lo < table.size; lo++) {
        for (size_t hi = lo; hi < table.size; hi++) {
            const int32_t expected = NaiveRangeMin(values, lo, hi);
            overlapWorst = MaxError(overlapWorst, SparseQueryMin(table, lo, hi) - expected);
            greedyWorst = MaxError(greedyWorst, GreedyRangeMin(table, lo, hi) - expected);
            ranges++;
        }
    }
    derived.minMaxError = overlapWorst;
    derived.greedyMaxError = greedyWorst;
    derived.queryRangeCount = ranges;
}

int32_t VerifyStoredBlocks(const SparseTable& table, const int32_t values[])
{
    int32_t worst = K_INT_ZERO;
    for (size_t k = 0; k < table.levelCount; k++) {
        const size_t span = Pow2(k);
        for (size_t i = 0; i + span <= table.size; i++) {
            worst = MaxError(worst, table.table[k][i] - NaiveRangeMin(values, i, i + span - K_SPARSE_LEVEL_BASE));
        }
    }
    return worst;
}

int32_t VerifyLogTable(const SparseTable& table)
{
    int32_t worst = K_INT_ZERO;
    for (size_t len = K_SPARSE_LEVEL_BASE; len <= table.size; len++) {
        size_t expected = 0;
        size_t span = K_SPARSE_LEVEL_BASE;
        while (span * K_SPARSE_TWO <= len) {
            span *= K_SPARSE_TWO;
            expected++;
        }
        const int32_t diff = static_cast<int32_t>(table.logTable[len]) - static_cast<int32_t>(expected);
        worst = MaxError(worst, diff);
    }
    return worst;
}

int32_t VerifyRebuild(const SparseCaseSpec& spec, const SparseTable& table)
{
    SparseTable rebuilt;
    BuildSparseTable(rebuilt, spec.values, spec.size);
    int32_t worst = K_INT_ZERO;
    for (size_t k = 0; k < K_SPARSE_MAX_LOG; k++) {
        for (size_t i = 0; i < K_SPARSE_MAX_SIZE; i++) {
            worst = MaxError(worst, table.table[k][i] - rebuilt.table[k][i]);
        }
    }
    return worst;
}

// === Helpers: Derived Metrics ===

void ComputeSparseQueries(const SparseCaseSpec& spec, SparseOutcome& outcome)
{
    SparseDerived& derived = outcome.derived;
    const SparseTable& table = outcome.table;
    derived.rangeMin = SparseQueryMin(table, spec.queryLo, spec.queryHi);
    derived.naiveMin = NaiveRangeMin(spec.values, spec.queryLo, spec.queryHi);
    derived.greedyMin = GreedyRangeMin(table, spec.queryLo, spec.queryHi);
    derived.logLevel = table.logTable[spec.queryHi - spec.queryLo + K_SPARSE_LEVEL_BASE];
    derived.blockLength = Pow2(derived.logLevel);
    derived.secondBlockStart = spec.queryHi - derived.blockLength + K_SPARSE_LEVEL_BASE;
    derived.blockMin = table.table[derived.logLevel][spec.queryLo];
    derived.secondBlockMin = table.table[derived.logLevel][derived.secondBlockStart];
    const size_t firstEnd = spec.queryLo + derived.blockLength - K_SPARSE_LEVEL_BASE;
    derived.overlapLength = (firstEnd >= derived.secondBlockStart)
        ? firstEnd - derived.secondBlockStart + K_SPARSE_LEVEL_BASE : 0;
}

void ComputeSparseErrors(const SparseCaseSpec& spec, SparseOutcome& outcome)
{
    SparseDerived& derived = outcome.derived;
    CrossCheckAllRanges(outcome.table, spec.values, derived);
    derived.tableMaxError = VerifyStoredBlocks(outcome.table, spec.values);
    derived.logMaxError = VerifyLogTable(outcome.table);
    derived.rebuildMaxError = VerifyRebuild(spec, outcome.table);
    int32_t sink = K_INT_ZERO;
    const size_t last = spec.size - K_SPARSE_LEVEL_BASE;
    derived.invertedRangeRejected = !SparseRangeMin(outcome.table, last, 0, &sink);
    derived.outOfBoundsRejected = !SparseRangeMin(outcome.table, 0, spec.size, &sink);
}

void FinalizeSparseChecks(SparseDerived& derived)
{
    derived.matchesNaive = derived.rangeMin == derived.naiveMin;
    derived.allRangesMatch = derived.minMaxError == K_INT_ZERO;
    derived.tableMatchesNaive = derived.tableMaxError == K_INT_ZERO;
    derived.greedyMatches = derived.greedyMaxError == K_INT_ZERO;
    derived.logTableMatches = derived.logMaxError == K_INT_ZERO;
    derived.rebuildStable = derived.rebuildMaxError == K_INT_ZERO;
    derived.isSane = derived.matchesNaive && derived.allRangesMatch && derived.tableMatchesNaive &&
        derived.greedyMatches && derived.logTableMatches && derived.rebuildStable &&
        derived.invertedRangeRejected && derived.outOfBoundsRejected;
}

int32_t ResolveSparseResult(SparseOp op, const SparseDerived& derived)
{
    if (op == SparseOp::RANGE_MIN) {
        return derived.rangeMin;
    }
    if (op == SparseOp::LOG_LEVEL) {
        return static_cast<int32_t>(derived.logLevel);
    }
    return derived.blockMin;
}

SparseOutcome SolveSparse(const SparseCaseSpec& spec)
{
    SparseOutcome outcome;
    BuildSparseTable(outcome.table, spec.values, spec.size);
    ComputeSparseQueries(spec, outcome);
    ComputeSparseErrors(spec, outcome);
    FinalizeSparseChecks(outcome.derived);
    outcome.result = ResolveSparseResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetSparseMetricProperties(napi_env env, napi_value result, const SparseDerived& derived)
{
    SetNamedInt32(env, result, "rangeMin", derived.rangeMin);
    SetNamedInt32(env, result, "naiveMin", derived.naiveMin);
    SetNamedInt32(env, result, "greedyMin", derived.greedyMin);
    SetNamedInt32(env, result, "blockMin", derived.blockMin);
    SetNamedInt32(env, result, "secondBlockMin", derived.secondBlockMin);
    SetNamedInt32(env, result, "minMaxError", derived.minMaxError);
    SetNamedInt32(env, result, "tableMaxError", derived.tableMaxError);
    SetNamedInt32(env, result, "greedyMaxError", derived.greedyMaxError);
    SetNamedInt32(env, result, "logMaxError", derived.logMaxError);
    SetNamedInt32(env, result, "rebuildMaxError", derived.rebuildMaxError);
    SetNamedInt32(env, result, "logLevel", static_cast<int32_t>(derived.logLevel));
    SetNamedInt32(env, result, "blockLength", static_cast<int32_t>(derived.blockLength));
    SetNamedInt32(env, result, "overlapLength", static_cast<int32_t>(derived.overlapLength));
    SetNamedInt32(env, result, "queryRangeCount", static_cast<int32_t>(derived.queryRangeCount));
}

void SetSparseCheckProperties(napi_env env, napi_value result, const SparseDerived& derived)
{
    SetNamedBool(env, result, "matchesNaive", derived.matchesNaive);
    SetNamedBool(env, result, "allRangesMatch", derived.allRangesMatch);
    SetNamedBool(env, result, "tableMatchesNaive", derived.tableMatchesNaive);
    SetNamedBool(env, result, "greedyMatches", derived.greedyMatches);
    SetNamedBool(env, result, "logTableMatches", derived.logTableMatches);
    SetNamedBool(env, result, "rebuildStable", derived.rebuildStable);
    SetNamedBool(env, result, "invertedRangeRejected", derived.invertedRangeRejected);
    SetNamedBool(env, result, "outOfBoundsRejected", derived.outOfBoundsRejected);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

napi_value BuildSparseResult(napi_env env, const SparseCaseSpec& spec, const SparseOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_SPARSE_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_SPARSE_DOMAIN_LABEL);
    SetNamedString(env, result, "op", SparseOpLabel(spec.op));
    SetNamedString(env, result, "description", SparseOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "size", static_cast<int32_t>(spec.size));
    SetNamedInt32(env, result, "queryLo", static_cast<int32_t>(spec.queryLo));
    SetNamedInt32(env, result, "queryHi", static_cast<int32_t>(spec.queryHi));
    SetNamedInt32(env, result, "levelCount", static_cast<int32_t>(outcome.table.levelCount));
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.size <= K_SPARSE_CATEGORY_SMALL_MAX)
        ? K_SPARSE_CATEGORY_LABEL_SMALL : K_SPARSE_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_SPARSE_DIFFICULTY_LABEL);
    SetSparseMetricProperties(env, result, outcome.derived);
    SetSparseCheckProperties(env, result, outcome.derived);
    napi_value values = BuildIntArray(env, spec.values, spec.size);
    NAPI_CALL(env, napi_set_named_property(env, result, "values", values));
    napi_value logs = BuildSizeArray(env, outcome.table.logTable, spec.size + K_SPARSE_LEVEL_BASE);
    NAPI_CALL(env, napi_set_named_property(env, result, "logTable", logs));
    napi_value row = BuildIntArray(env, outcome.table.table[outcome.derived.logLevel], spec.size);
    NAPI_CALL(env, napi_set_named_property(env, result, "queryLevelRow", row));
    return result;
}

// === Test Entry ===

static napi_value RunSparseCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_SPARSE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid sparse case");
        return nullptr;
    }
    const auto spec = GetSparseCaseSpec(caseIndex);
    const SparseOutcome outcome = SolveSparse(spec);
    return BuildSparseResult(env, spec, outcome);
}

}  // namespace

static napi_value InitSparseTableSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_SPARSE_CASE_COUNT);
    exportNames.reserve(K_SPARSE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_SPARSE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testSparseTableCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunSparseCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_sparseTableSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitSparseTableSuite,
    .nm_modname = "sparse_table_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterSparseTableSuiteModule(void)
{
    napi_module_register(&g_sparseTableSuiteModule);
}