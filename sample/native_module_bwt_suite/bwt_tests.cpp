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

// This suite exercises the Burrows-Wheeler transform over a small symbol
// alphabet. Each case sorts all rotations with a bounded insertion sort,
// verifies the sorted table is non-decreasing, checks the last column is a
// permutation of the input via histogram equality, and reconstructs the input
// through LF-mapping with zero mismatches. Negative path: a deliberately
// corrupted last column must fail to round-trip.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_BWT_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Input Sizes ---
constexpr size_t K_BWT_LEN_MIN = 12;
constexpr size_t K_BWT_LEN_SPAN = 13;
constexpr size_t K_BWT_MAX_LEN = K_BWT_LEN_MIN + K_BWT_LEN_SPAN - 1;

// --- Alphabet & Mixing ---
constexpr size_t K_BWT_ALPHABET_SIZE = 3;
constexpr size_t K_BWT_BINARY_ALPHABET = 2;
constexpr size_t K_BWT_CASE_MIX = 7;
constexpr size_t K_BWT_RUN_LEN = 3;
constexpr int32_t K_SYMBOL_BASE_CHAR = 'a';

// --- Generation Modes ---
constexpr size_t K_BWT_MODE_CYCLE = 4;
constexpr size_t K_BWT_MODE_MIXED = 0;
constexpr size_t K_BWT_MODE_RUNS = 1;
constexpr size_t K_BWT_MODE_SINGLE = 2;
constexpr size_t K_BWT_MODE_PERIODIC = 3;

// --- Op Cycle ---
constexpr size_t K_BWT_OP_CYCLE = 3;
constexpr size_t K_BWT_OP_INDEX_TRANSFORM_CHAR = 0;
constexpr size_t K_BWT_OP_INDEX_PRIMARY_INDEX = 1;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;

// --- Corruption Fixture ---
constexpr int32_t K_BWT_CORRUPT_SHIFT = 1;

// --- Input Size Category ---
constexpr size_t K_BWT_CATEGORY_SMALL_MAX = 16;
const char* const K_BWT_CATEGORY_LABEL_SMALL = "small";
const char* const K_BWT_CATEGORY_LABEL_LARGE = "large";
const char* const K_BWT_DIFFICULTY_LABEL = "quadratic_sort";

// --- Mode Labels ---
const char* const K_BWT_MODE_LABEL_MIXED = "mixed";
const char* const K_BWT_MODE_LABEL_RUNS = "runs";
const char* const K_BWT_MODE_LABEL_SINGLE = "single";
const char* const K_BWT_MODE_LABEL_PERIODIC = "periodic";

// --- Op Labels ---
const char* const K_BWT_OP_LABEL_TRANSFORM_CHAR = "TRANSFORM_CHAR";
const char* const K_BWT_OP_LABEL_PRIMARY_INDEX = "PRIMARY_INDEX";
const char* const K_BWT_OP_LABEL_ROUNDTRIP_OK = "ROUNDTRIP_OK";

// --- Op Descriptions ---
const char* const K_BWT_OP_DESC_TRANSFORM_CHAR = "character code at the query position of the BWT last column";
const char* const K_BWT_OP_DESC_PRIMARY_INDEX = "row of the original string in the sorted rotation table";
const char* const K_BWT_OP_DESC_ROUNDTRIP_OK = "whether inverse BWT reconstructs the input exactly";

// --- Domain & Category Labels ---
const char* const K_BWT_DOMAIN_LABEL = "string_transform";
const char* const K_BWT_CATEGORY_LABEL = "burrows_wheeler";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class BwtOp {
    TRANSFORM_CHAR,
    PRIMARY_INDEX,
    ROUNDTRIP_OK,
};

struct BwtCaseSpec {
    std::string name;
    BwtOp op;
    size_t caseNumber;
    size_t mode;
    size_t size;
    size_t queryPos;
    int32_t symbols[K_BWT_MAX_LEN];
};

struct BwtDerived {
    int32_t primaryIndex;
    int32_t queryChar;
    int32_t roundTripMismatches;
    int32_t corruptMismatches;
    int32_t bwtRunCount;
    int32_t inputRunCount;
    int32_t distinctChars;
    bool roundTripHolds;
    bool sortedOrderHolds;
    bool histogramHolds;
    bool primaryRowHolds;
    bool corruptedRejected;
    bool isSane;
};

struct BwtOutcome {
    int32_t result;
    int32_t column[K_BWT_MAX_LEN];
    int32_t firstColumn[K_BWT_MAX_LEN];
    int32_t restored[K_BWT_MAX_LEN];
    int32_t corruptedRestored[K_BWT_MAX_LEN];
    int32_t rotationOrder[K_BWT_MAX_LEN];
    int32_t lfMapping[K_BWT_MAX_LEN];
    int32_t inputHistogram[K_BWT_ALPHABET_SIZE];
    int32_t columnHistogram[K_BWT_ALPHABET_SIZE];
    BwtDerived derived;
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

BwtOp ResolveBwtOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_BWT_OP_CYCLE;
    if (cycle == K_BWT_OP_INDEX_TRANSFORM_CHAR) {
        return BwtOp::TRANSFORM_CHAR;
    }
    if (cycle == K_BWT_OP_INDEX_PRIMARY_INDEX) {
        return BwtOp::PRIMARY_INDEX;
    }
    return BwtOp::ROUNDTRIP_OK;
}

BwtCaseSpec GetBwtCaseSpec(size_t caseIndex)
{
    BwtCaseSpec spec;
    spec.caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    spec.name = BuildIndexedName("bwtCase", spec.caseNumber);
    spec.op = ResolveBwtOp(spec.caseNumber);
    spec.mode = spec.caseNumber % K_BWT_MODE_CYCLE;
    spec.size = K_BWT_LEN_MIN + (spec.caseNumber % K_BWT_LEN_SPAN);
    spec.queryPos = (spec.caseNumber - K_FIRST_CASE_NUMBER) % spec.size;
    for (size_t i = 0; i < spec.size; i++) {
        if (spec.mode == K_BWT_MODE_RUNS) {
            spec.symbols[i] = static_cast<int32_t>((i / K_BWT_RUN_LEN) % K_BWT_ALPHABET_SIZE);
        } else if (spec.mode == K_BWT_MODE_SINGLE) {
            spec.symbols[i] = (i == spec.caseNumber % spec.size) ? K_INT_ONE : K_INT_ZERO;
        } else if (spec.mode == K_BWT_MODE_PERIODIC) {
            spec.symbols[i] = static_cast<int32_t>((i + spec.caseNumber) % K_BWT_BINARY_ALPHABET);
        } else {
            const size_t mixed = i * i + spec.caseNumber * K_BWT_CASE_MIX;
            spec.symbols[i] = static_cast<int32_t>(mixed % K_BWT_ALPHABET_SIZE);
        }
    }
    return spec;
}

const char* BwtModeLabel(size_t mode)
{
    if (mode == K_BWT_MODE_MIXED) {
        return K_BWT_MODE_LABEL_MIXED;
    }
    if (mode == K_BWT_MODE_RUNS) {
        return K_BWT_MODE_LABEL_RUNS;
    }
    if (mode == K_BWT_MODE_SINGLE) {
        return K_BWT_MODE_LABEL_SINGLE;
    }
    return K_BWT_MODE_LABEL_PERIODIC;
}

const char* BwtOpLabel(BwtOp op)
{
    if (op == BwtOp::TRANSFORM_CHAR) {
        return K_BWT_OP_LABEL_TRANSFORM_CHAR;
    }
    if (op == BwtOp::PRIMARY_INDEX) {
        return K_BWT_OP_LABEL_PRIMARY_INDEX;
    }
    return K_BWT_OP_LABEL_ROUNDTRIP_OK;
}

const char* BwtOpDescription(BwtOp op)
{
    if (op == BwtOp::TRANSFORM_CHAR) {
        return K_BWT_OP_DESC_TRANSFORM_CHAR;
    }
    if (op == BwtOp::PRIMARY_INDEX) {
        return K_BWT_OP_DESC_PRIMARY_INDEX;
    }
    return K_BWT_OP_DESC_ROUNDTRIP_OK;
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

std::string SymbolsToString(const int32_t symbols[], size_t count)
{
    std::string text;
    text.reserve(count);
    for (size_t i = 0; i < count; i++) {
        text.push_back(static_cast<char>(K_SYMBOL_BASE_CHAR + symbols[i]));
    }
    return text;
}

// === Helpers: Rotation Sorting & Forward Transform ===

int32_t CompareRotations(const int32_t symbols[], size_t size, size_t left, size_t right)
{
    if (size == 0) {
        return K_INT_ZERO;
    }
    for (size_t k = 0; k < size; k++) {
        const int32_t a = symbols[(left + k) % size];
        const int32_t b = symbols[(right + k) % size];
        if (a != b) {
            return a - b;
        }
    }
    return K_INT_ZERO;
}

void SortRotations(const int32_t symbols[], size_t size, size_t order[])
{
    for (size_t i = 0; i < size; i++) {
        order[i] = i;
    }
    for (size_t i = 1; i < size; i++) {
        const size_t current = order[i];
        size_t j = i;
        while (j > 0 && CompareRotations(symbols, size, order[j - 1], current) > K_INT_ZERO) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = current;
    }
}

size_t ForwardBwt(const int32_t symbols[], size_t size, const size_t order[], int32_t column[])
{
    if (size == 0) {
        return 0;
    }
    for (size_t i = 0; i < size; i++) {
        column[i] = symbols[(order[i] + size - 1) % size];
    }
    for (size_t i = 0; i < size; i++) {
        if (CompareRotations(symbols, size, order[i], 0) == K_INT_ZERO) {
            return i;
        }
    }
    return 0;
}

// === Helpers: Inverse Transform ===

void BuildLfMapping(const int32_t column[], size_t size, int32_t lf[])
{
    int32_t counts[K_BWT_ALPHABET_SIZE] = {K_INT_ZERO};
    for (size_t i = 0; i < size; i++) {
        counts[column[i]]++;
    }
    int32_t base[K_BWT_ALPHABET_SIZE];
    int32_t running = K_INT_ZERO;
    for (size_t c = 0; c < K_BWT_ALPHABET_SIZE; c++) {
        base[c] = running;
        running += counts[c];
    }
    int32_t seen[K_BWT_ALPHABET_SIZE] = {K_INT_ZERO};
    for (size_t i = 0; i < size; i++) {
        lf[i] = base[column[i]] + seen[column[i]];
        seen[column[i]]++;
    }
}

void InverseBwt(const int32_t column[], size_t size, size_t primary, const int32_t lf[], int32_t restored[])
{
    size_t row = primary;
    for (size_t k = size; k > 0; k--) {
        restored[k - 1] = column[row];
        row = static_cast<size_t>(lf[row]);
    }
}

// === Helpers: Sequence Metrics ===

int32_t CountMismatches(const int32_t left[], const int32_t right[], size_t size)
{
    int32_t count = K_INT_ZERO;
    for (size_t i = 0; i < size; i++) {
        if (left[i] != right[i]) {
            count++;
        }
    }
    return count;
}

int32_t CountRuns(const int32_t values[], size_t size)
{
    int32_t runs = K_INT_ONE;
    for (size_t i = 1; i < size; i++) {
        if (values[i] != values[i - 1]) {
            runs++;
        }
    }
    return runs;
}

void BuildHistogram(const int32_t values[], size_t size, int32_t histogram[])
{
    for (size_t c = 0; c < K_BWT_ALPHABET_SIZE; c++) {
        histogram[c] = K_INT_ZERO;
    }
    for (size_t i = 0; i < size; i++) {
        histogram[values[i]]++;
    }
}

void BuildFirstColumn(const int32_t histogram[], size_t size, int32_t firstColumn[])
{
    size_t pos = 0;
    for (size_t c = 0; c < K_BWT_ALPHABET_SIZE; c++) {
        for (int32_t k = 0; k < histogram[c]; k++) {
            if (pos < size) {
                firstColumn[pos] = static_cast<int32_t>(c);
                pos++;
            }
        }
    }
}

// === Helpers: Derived Invariants ===

void ComputeBwtArrays(const BwtCaseSpec& spec, size_t order[], BwtOutcome& outcome)
{
    SortRotations(spec.symbols, spec.size, order);
    const size_t primary = ForwardBwt(spec.symbols, spec.size, order, outcome.column);
    outcome.derived.primaryIndex = static_cast<int32_t>(primary);
    BuildLfMapping(outcome.column, spec.size, outcome.lfMapping);
    InverseBwt(outcome.column, spec.size, primary, outcome.lfMapping, outcome.restored);
    BuildHistogram(spec.symbols, spec.size, outcome.inputHistogram);
    BuildHistogram(outcome.column, spec.size, outcome.columnHistogram);
    BuildFirstColumn(outcome.columnHistogram, spec.size, outcome.firstColumn);
    for (size_t i = 0; i < spec.size; i++) {
        outcome.rotationOrder[i] = static_cast<int32_t>(order[i]);
    }
}

void ComputeBwtCorruption(const BwtCaseSpec& spec, BwtOutcome& outcome)
{
    int32_t corrupted[K_BWT_MAX_LEN];
    for (size_t i = 0; i < spec.size; i++) {
        corrupted[i] = outcome.column[i];
    }
    // The primary row is the first cell the inverse reads, so corrupting it
    // guarantees the reconstruction differs regardless of the LF orbit.
    const size_t corruptPos = static_cast<size_t>(outcome.derived.primaryIndex);
    corrupted[corruptPos] = (corrupted[corruptPos] + K_BWT_CORRUPT_SHIFT) %
        static_cast<int32_t>(K_BWT_ALPHABET_SIZE);
    int32_t lf[K_BWT_MAX_LEN];
    BuildLfMapping(corrupted, spec.size, lf);
    InverseBwt(corrupted, spec.size, static_cast<size_t>(outcome.derived.primaryIndex), lf,
        outcome.corruptedRestored);
    outcome.derived.corruptMismatches = CountMismatches(spec.symbols, outcome.corruptedRestored, spec.size);
}

void ComputeBwtChecks(const BwtCaseSpec& spec, const size_t order[], BwtOutcome& outcome)
{
    BwtDerived& derived = outcome.derived;
    derived.roundTripMismatches = CountMismatches(spec.symbols, outcome.restored, spec.size);
    derived.sortedOrderHolds = true;
    for (size_t i = 1; i < spec.size; i++) {
        if (CompareRotations(spec.symbols, spec.size, order[i - 1], order[i]) > K_INT_ZERO) {
            derived.sortedOrderHolds = false;
        }
    }
    derived.histogramHolds = true;
    derived.distinctChars = K_INT_ZERO;
    for (size_t c = 0; c < K_BWT_ALPHABET_SIZE; c++) {
        if (outcome.inputHistogram[c] != outcome.columnHistogram[c]) {
            derived.histogramHolds = false;
        }
        if (outcome.inputHistogram[c] > K_INT_ZERO) {
            derived.distinctChars++;
        }
    }
    derived.primaryRowHolds =
        CompareRotations(spec.symbols, spec.size, order[static_cast<size_t>(derived.primaryIndex)], 0) == K_INT_ZERO;
    derived.bwtRunCount = CountRuns(outcome.column, spec.size);
    derived.inputRunCount = CountRuns(spec.symbols, spec.size);
    derived.queryChar = K_SYMBOL_BASE_CHAR + outcome.column[spec.queryPos];
}

void FinalizeBwtChecks(BwtDerived& derived)
{
    derived.roundTripHolds = derived.roundTripMismatches == K_INT_ZERO;
    derived.corruptedRejected = derived.corruptMismatches > K_INT_ZERO;
    derived.isSane = derived.roundTripHolds && derived.sortedOrderHolds && derived.histogramHolds &&
        derived.primaryRowHolds && derived.corruptedRejected;
}

int32_t ResolveBwtResult(BwtOp op, const BwtDerived& derived)
{
    if (op == BwtOp::TRANSFORM_CHAR) {
        return derived.queryChar;
    }
    if (op == BwtOp::PRIMARY_INDEX) {
        return derived.primaryIndex;
    }
    return derived.roundTripHolds ? K_INT_ONE : K_INT_ZERO;
}

BwtOutcome SolveBwt(const BwtCaseSpec& spec)
{
    size_t order[K_BWT_MAX_LEN];
    BwtOutcome outcome;
    ComputeBwtArrays(spec, order, outcome);
    ComputeBwtCorruption(spec, outcome);
    ComputeBwtChecks(spec, order, outcome);
    FinalizeBwtChecks(outcome.derived);
    outcome.result = ResolveBwtResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetBwtMetricProperties(napi_env env, napi_value result, const BwtDerived& derived)
{
    SetNamedInt32(env, result, "primaryIndex", derived.primaryIndex);
    SetNamedInt32(env, result, "queryChar", derived.queryChar);
    SetNamedInt32(env, result, "roundTripMismatches", derived.roundTripMismatches);
    SetNamedInt32(env, result, "corruptMismatches", derived.corruptMismatches);
    SetNamedInt32(env, result, "bwtRunCount", derived.bwtRunCount);
    SetNamedInt32(env, result, "inputRunCount", derived.inputRunCount);
    SetNamedInt32(env, result, "distinctChars", derived.distinctChars);
}

void SetBwtCheckProperties(napi_env env, napi_value result, const BwtDerived& derived)
{
    SetNamedBool(env, result, "roundTripHolds", derived.roundTripHolds);
    SetNamedBool(env, result, "sortedOrderHolds", derived.sortedOrderHolds);
    SetNamedBool(env, result, "histogramHolds", derived.histogramHolds);
    SetNamedBool(env, result, "primaryRowHolds", derived.primaryRowHolds);
    SetNamedBool(env, result, "corruptedRejected", derived.corruptedRejected);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

void SetBwtHeaderProperties(napi_env env, napi_value result, const BwtCaseSpec& spec,
    const BwtOutcome& outcome)
{
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_BWT_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_BWT_DOMAIN_LABEL);
    SetNamedString(env, result, "op", BwtOpLabel(spec.op));
    SetNamedString(env, result, "description", BwtOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "size", static_cast<int32_t>(spec.size));
    SetNamedInt32(env, result, "queryPos", static_cast<int32_t>(spec.queryPos));
    SetNamedInt32(env, result, "result", outcome.result);
    SetNamedString(env, result, "input", SymbolsToString(spec.symbols, spec.size));
    SetNamedString(env, result, "bwt", SymbolsToString(outcome.column, spec.size));
    SetNamedString(env, result, "modeLabel", BwtModeLabel(spec.mode));
    const char* sizeCategory = (spec.size <= K_BWT_CATEGORY_SMALL_MAX)
        ? K_BWT_CATEGORY_LABEL_SMALL : K_BWT_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_BWT_DIFFICULTY_LABEL);
}

bool SetBwtArrayProperty(napi_env env, napi_value result, const char* name, const int32_t values[], size_t size)
{
    napi_value array = BuildIntArray(env, values, size);
    if (array == nullptr) {
        return false;
    }
    return napi_set_named_property(env, result, name, array) == napi_ok;
}

bool SetBwtArrayProperties(napi_env env, napi_value result, const BwtCaseSpec& spec, const BwtOutcome& outcome)
{
    if (!SetBwtArrayProperty(env, result, "column", outcome.column, spec.size)) {
        return false;
    }
    if (!SetBwtArrayProperty(env, result, "firstColumn", outcome.firstColumn, spec.size)) {
        return false;
    }
    if (!SetBwtArrayProperty(env, result, "restored", outcome.restored, spec.size)) {
        return false;
    }
    if (!SetBwtArrayProperty(env, result, "corruptedRestored", outcome.corruptedRestored, spec.size)) {
        return false;
    }
    if (!SetBwtArrayProperty(env, result, "rotationOrder", outcome.rotationOrder, spec.size)) {
        return false;
    }
    if (!SetBwtArrayProperty(env, result, "lfMapping", outcome.lfMapping, spec.size)) {
        return false;
    }
    if (!SetBwtArrayProperty(env, result, "inputHistogram", outcome.inputHistogram, K_BWT_ALPHABET_SIZE)) {
        return false;
    }
    return SetBwtArrayProperty(env, result, "columnHistogram", outcome.columnHistogram, K_BWT_ALPHABET_SIZE);
}

napi_value BuildBwtResult(napi_env env, const BwtCaseSpec& spec, const BwtOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetBwtHeaderProperties(env, result, spec, outcome);
    SetBwtMetricProperties(env, result, outcome.derived);
    SetBwtCheckProperties(env, result, outcome.derived);
    SetBwtArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunBwtCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_BWT_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid bwt case");
        return nullptr;
    }
    const auto spec = GetBwtCaseSpec(caseIndex);
    const BwtOutcome outcome = SolveBwt(spec);
    return BuildBwtResult(env, spec, outcome);
}

}  // namespace

static napi_value InitBwtSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_BWT_CASE_COUNT);
    exportNames.reserve(K_BWT_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_BWT_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testBwtCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunBwtCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_bwtSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitBwtSuite,
    .nm_modname = "bwt_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterBwtSuiteModule(void)
{
    napi_module_register(&g_bwtSuiteModule);
}
