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

// This suite exercises a Fenwick tree (binary indexed tree) supporting point
// addition and prefix/range sums. Each case cross-checks every prefix against
// a naive accumulation, compares the linear-time build against the repeated
// addition build, and verifies that applying the update sequence followed by
// its negation restores the original prefix sums exactly.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_FENWICK_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Array Sizes ---
constexpr size_t K_FENWICK_MAX_SIZE = 32;
constexpr size_t K_FENWICK_SIZE_CYCLE = 3;
constexpr size_t K_FENWICK_SIZE_SMALL = 8;
constexpr size_t K_FENWICK_SIZE_MEDIUM = 16;
constexpr size_t K_FENWICK_SIZE_LARGE = 32;
constexpr size_t K_FENWICK_SIZE_INDEX_SMALL = 0;
constexpr size_t K_FENWICK_SIZE_INDEX_MEDIUM = 1;
constexpr size_t K_FENWICK_INDEX_BASE = 1;

// --- Op Cycle ---
constexpr size_t K_FENWICK_OP_CYCLE = 3;
constexpr size_t K_FENWICK_OP_INDEX_PREFIX = 0;
constexpr size_t K_FENWICK_OP_INDEX_RANGE = 1;
constexpr size_t K_FENWICK_OP_INDEX_POINT = 2;

// --- Query Range ---
constexpr size_t K_RANGE_LO_DIVISOR = 2;

// --- Value Generation ---
constexpr size_t K_VALUE_STEP = 13;
constexpr size_t K_VALUE_CASE_MIX = 29;
constexpr size_t K_VALUE_MODULUS = 41;
constexpr int32_t K_VALUE_OFFSET = 20;

// --- Update Sequence ---
constexpr size_t K_FENWICK_UPDATE_COUNT = 6;
constexpr size_t K_DELTA_STEP = 17;
constexpr size_t K_DELTA_MODULUS = 23;
constexpr int32_t K_DELTA_OFFSET = 11;
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;

// --- Size Category ---
constexpr size_t K_FENWICK_CATEGORY_SMALL_MAX = 8;
const char* const K_FENWICK_CATEGORY_LABEL_SMALL = "small";
const char* const K_FENWICK_CATEGORY_LABEL_LARGE = "large";
const char* const K_FENWICK_DIFFICULTY_LABEL = "logarithmic_query";

// --- Op Labels ---
const char* const K_FENWICK_OP_LABEL_PREFIX = "PREFIX_SUM";
const char* const K_FENWICK_OP_LABEL_RANGE = "RANGE_SUM";
const char* const K_FENWICK_OP_LABEL_POINT = "POINT_VALUE";

// --- Op Descriptions ---
const char* const K_FENWICK_OP_DESC_PREFIX = "prefix sum through the query index after updates";
const char* const K_FENWICK_OP_DESC_RANGE = "sum over the inclusive query range after updates";
const char* const K_FENWICK_OP_DESC_POINT = "value stored at the query index after updates";

// --- Domain & Category Labels ---
const char* const K_FENWICK_DOMAIN_LABEL = "prefix_structure";
const char* const K_FENWICK_CATEGORY_LABEL = "fenwick_tree";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class FenwickOp {
    PREFIX_SUM,
    RANGE_SUM,
    POINT_VALUE,
};

struct FenwickTree {
    size_t size;
    int32_t nodes[K_FENWICK_MAX_SIZE + 1];
};

struct FenwickCaseSpec {
    std::string name;
    FenwickOp op;
    size_t caseNumber;
    size_t size;
    size_t queryIndex;
    size_t rangeLo;
    size_t rangeHi;
    int32_t initial[K_FENWICK_MAX_SIZE];
    int32_t updated[K_FENWICK_MAX_SIZE];
    size_t updateIndex[K_FENWICK_UPDATE_COUNT];
    int32_t updateDelta[K_FENWICK_UPDATE_COUNT];
};

struct FenwickDerived {
    int32_t prefixSum;
    int32_t rangeSum;
    int32_t pointValue;
    int32_t totalSum;
    int32_t naivePrefix;
    int32_t naiveRange;
    int32_t naivePoint;
    int32_t prefixMaxError;
    int32_t buildMaxError;
    int32_t restoreMaxError;
    size_t lowbitValue;
    bool matchesNaivePrefix;
    bool matchesNaiveRange;
    bool matchesNaivePoint;
    bool buildAgrees;
    bool updateRestores;
    bool allPrefixesMatch;
    bool isSane;
};

struct FenwickOutcome {
    int32_t result;
    FenwickTree tree;
    int32_t prefixSums[K_FENWICK_MAX_SIZE + 1];
    FenwickDerived derived;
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

size_t ResolveFenwickSize(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_FENWICK_SIZE_CYCLE;
    if (cycle == K_FENWICK_SIZE_INDEX_SMALL) {
        return K_FENWICK_SIZE_SMALL;
    }
    if (cycle == K_FENWICK_SIZE_INDEX_MEDIUM) {
        return K_FENWICK_SIZE_MEDIUM;
    }
    return K_FENWICK_SIZE_LARGE;
}

FenwickOp ResolveFenwickOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_FENWICK_OP_CYCLE;
    if (cycle == K_FENWICK_OP_INDEX_PREFIX) {
        return FenwickOp::PREFIX_SUM;
    }
    if (cycle == K_FENWICK_OP_INDEX_RANGE) {
        return FenwickOp::RANGE_SUM;
    }
    return FenwickOp::POINT_VALUE;
}

void FillFenwickUpdates(FenwickCaseSpec& spec)
{
    for (size_t k = 0; k < K_FENWICK_UPDATE_COUNT; k++) {
        const size_t step = k + K_FENWICK_INDEX_BASE;
        spec.updateIndex[k] = (spec.caseNumber * step) % spec.size;
        spec.updateDelta[k] = static_cast<int32_t>((step * K_DELTA_STEP) % K_DELTA_MODULUS) - K_DELTA_OFFSET;
    }
}

FenwickCaseSpec GetFenwickCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    FenwickCaseSpec spec;
    spec.name = BuildIndexedName("fenwickCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.size = ResolveFenwickSize(caseNumber);
    spec.queryIndex = (caseNumber - K_FIRST_CASE_NUMBER) % spec.size;
    spec.rangeLo = spec.queryIndex / K_RANGE_LO_DIVISOR;
    spec.rangeHi = spec.queryIndex;
    spec.op = ResolveFenwickOp(caseNumber);
    for (size_t i = 0; i < K_FENWICK_MAX_SIZE; i++) {
        spec.initial[i] = K_INT_ZERO;
        spec.updated[i] = K_INT_ZERO;
    }
    for (size_t i = 0; i < spec.size; i++) {
        const size_t mixed = i * K_VALUE_STEP + caseNumber * K_VALUE_CASE_MIX;
        spec.initial[i] = static_cast<int32_t>(mixed % K_VALUE_MODULUS) - K_VALUE_OFFSET;
        spec.updated[i] = spec.initial[i];
    }
    FillFenwickUpdates(spec);
    for (size_t k = 0; k < K_FENWICK_UPDATE_COUNT; k++) {
        spec.updated[spec.updateIndex[k]] += spec.updateDelta[k];
    }
    return spec;
}

const char* FenwickOpLabel(FenwickOp op)
{
    if (op == FenwickOp::PREFIX_SUM) {
        return K_FENWICK_OP_LABEL_PREFIX;
    }
    if (op == FenwickOp::RANGE_SUM) {
        return K_FENWICK_OP_LABEL_RANGE;
    }
    return K_FENWICK_OP_LABEL_POINT;
}

const char* FenwickOpDescription(FenwickOp op)
{
    if (op == FenwickOp::PREFIX_SUM) {
        return K_FENWICK_OP_DESC_PREFIX;
    }
    if (op == FenwickOp::RANGE_SUM) {
        return K_FENWICK_OP_DESC_RANGE;
    }
    return K_FENWICK_OP_DESC_POINT;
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

// === Helpers: Fenwick Tree Operations ===

size_t Lowbit(size_t index)
{
    return index & (~index + K_FENWICK_INDEX_BASE);
}

void FenwickReset(FenwickTree& tree, size_t size)
{
    tree.size = size;
    for (size_t i = 0; i <= K_FENWICK_MAX_SIZE; i++) {
        tree.nodes[i] = K_INT_ZERO;
    }
}

void FenwickAdd(FenwickTree& tree, size_t index, int32_t delta)
{
    size_t idx = index + K_FENWICK_INDEX_BASE;
    while (idx <= tree.size) {
        tree.nodes[idx] += delta;
        idx += Lowbit(idx);
    }
}

int32_t FenwickPrefix(const FenwickTree& tree, size_t index)
{
    int32_t sum = K_INT_ZERO;
    size_t idx = index + K_FENWICK_INDEX_BASE;
    while (idx > 0) {
        sum += tree.nodes[idx];
        idx -= Lowbit(idx);
    }
    return sum;
}

void FenwickBuildByAdds(FenwickTree& tree, const int32_t values[], size_t size)
{
    FenwickReset(tree, size);
    for (size_t i = 0; i < size; i++) {
        FenwickAdd(tree, i, values[i]);
    }
}

void FenwickBuildLinear(FenwickTree& tree, const int32_t values[], size_t size)
{
    FenwickReset(tree, size);
    for (size_t i = 0; i < size; i++) {
        tree.nodes[i + K_FENWICK_INDEX_BASE] = values[i];
    }
    for (size_t i = K_FENWICK_INDEX_BASE; i <= size; i++) {
        const size_t parent = i + Lowbit(i);
        if (parent <= size) {
            tree.nodes[parent] += tree.nodes[i];
        }
    }
}

// === Helpers: Naive Reference ===

int32_t NaivePrefix(const int32_t values[], size_t index)
{
    int32_t sum = K_INT_ZERO;
    for (size_t i = 0; i <= index; i++) {
        sum += values[i];
    }
    return sum;
}

int32_t NaiveRange(const int32_t values[], size_t lo, size_t hi)
{
    int32_t sum = K_INT_ZERO;
    for (size_t i = lo; i <= hi; i++) {
        sum += values[i];
    }
    return sum;
}

int32_t PrefixMaxError(const FenwickTree& tree, const int32_t values[], size_t size)
{
    int32_t worst = K_INT_ZERO;
    for (size_t i = 0; i < size; i++) {
        const int32_t diff = FenwickPrefix(tree, i) - NaivePrefix(values, i);
        const int32_t absDiff = (diff < K_INT_ZERO) ? -diff : diff;
        if (absDiff > worst) {
            worst = absDiff;
        }
    }
    return worst;
}

int32_t TreeMaxError(const FenwickTree& left, const FenwickTree& right)
{
    int32_t worst = K_INT_ZERO;
    for (size_t i = K_FENWICK_INDEX_BASE; i <= left.size; i++) {
        const int32_t diff = left.nodes[i] - right.nodes[i];
        const int32_t absDiff = (diff < K_INT_ZERO) ? -diff : diff;
        if (absDiff > worst) {
            worst = absDiff;
        }
    }
    return worst;
}

// === Helpers: Update Reversal ===

int32_t VerifyUpdateReversal(const FenwickCaseSpec& spec)
{
    FenwickTree tree;
    FenwickBuildByAdds(tree, spec.initial, spec.size);
    for (size_t k = 0; k < K_FENWICK_UPDATE_COUNT; k++) {
        FenwickAdd(tree, spec.updateIndex[k], spec.updateDelta[k]);
    }
    for (size_t k = 0; k < K_FENWICK_UPDATE_COUNT; k++) {
        FenwickAdd(tree, spec.updateIndex[k], -spec.updateDelta[k]);
    }
    return PrefixMaxError(tree, spec.initial, spec.size);
}

// === Helpers: Derived Metrics ===

void ComputeFenwickQueries(const FenwickCaseSpec& spec, FenwickOutcome& outcome)
{
    FenwickDerived& derived = outcome.derived;
    derived.prefixSum = FenwickPrefix(outcome.tree, spec.queryIndex);
    derived.rangeSum = FenwickPrefix(outcome.tree, spec.rangeHi);
    if (spec.rangeLo > 0) {
        derived.rangeSum -= FenwickPrefix(outcome.tree, spec.rangeLo - K_FENWICK_INDEX_BASE);
    }
    derived.pointValue = spec.updated[spec.queryIndex];
    derived.totalSum = FenwickPrefix(outcome.tree, spec.size - K_FENWICK_INDEX_BASE);
    derived.naivePrefix = NaivePrefix(spec.updated, spec.queryIndex);
    derived.naiveRange = NaiveRange(spec.updated, spec.rangeLo, spec.rangeHi);
    derived.naivePoint = spec.updated[spec.queryIndex];
    derived.lowbitValue = Lowbit(spec.queryIndex + K_FENWICK_INDEX_BASE);
    for (size_t i = 0; i < spec.size; i++) {
        outcome.prefixSums[i] = FenwickPrefix(outcome.tree, i);
    }
}

void ComputeFenwickErrors(const FenwickCaseSpec& spec, FenwickOutcome& outcome)
{
    FenwickTree linear;
    FenwickBuildLinear(linear, spec.updated, spec.size);
    FenwickDerived& derived = outcome.derived;
    derived.prefixMaxError = PrefixMaxError(outcome.tree, spec.updated, spec.size);
    derived.buildMaxError = TreeMaxError(outcome.tree, linear);
    derived.restoreMaxError = VerifyUpdateReversal(spec);
}

void FinalizeFenwickChecks(FenwickDerived& derived)
{
    derived.matchesNaivePrefix = derived.prefixSum == derived.naivePrefix;
    derived.matchesNaiveRange = derived.rangeSum == derived.naiveRange;
    derived.matchesNaivePoint = derived.pointValue == derived.naivePoint;
    derived.buildAgrees = derived.buildMaxError == K_INT_ZERO;
    derived.updateRestores = derived.restoreMaxError == K_INT_ZERO;
    derived.allPrefixesMatch = derived.prefixMaxError == K_INT_ZERO;
    derived.isSane = derived.matchesNaivePrefix && derived.matchesNaiveRange && derived.matchesNaivePoint &&
        derived.buildAgrees && derived.updateRestores && derived.allPrefixesMatch;
}

int32_t ResolveFenwickResult(FenwickOp op, const FenwickDerived& derived)
{
    if (op == FenwickOp::PREFIX_SUM) {
        return derived.prefixSum;
    }
    if (op == FenwickOp::RANGE_SUM) {
        return derived.rangeSum;
    }
    return derived.pointValue;
}

FenwickOutcome SolveFenwick(const FenwickCaseSpec& spec)
{
    FenwickOutcome outcome;
    FenwickBuildByAdds(outcome.tree, spec.updated, spec.size);
    ComputeFenwickQueries(spec, outcome);
    ComputeFenwickErrors(spec, outcome);
    FinalizeFenwickChecks(outcome.derived);
    outcome.result = ResolveFenwickResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetFenwickMetricProperties(napi_env env, napi_value result, const FenwickDerived& derived)
{
    SetNamedInt32(env, result, "prefixSum", derived.prefixSum);
    SetNamedInt32(env, result, "rangeSum", derived.rangeSum);
    SetNamedInt32(env, result, "pointValue", derived.pointValue);
    SetNamedInt32(env, result, "totalSum", derived.totalSum);
    SetNamedInt32(env, result, "naivePrefix", derived.naivePrefix);
    SetNamedInt32(env, result, "naiveRange", derived.naiveRange);
    SetNamedInt32(env, result, "naivePoint", derived.naivePoint);
    SetNamedInt32(env, result, "prefixMaxError", derived.prefixMaxError);
    SetNamedInt32(env, result, "buildMaxError", derived.buildMaxError);
    SetNamedInt32(env, result, "restoreMaxError", derived.restoreMaxError);
    SetNamedInt32(env, result, "lowbitValue", static_cast<int32_t>(derived.lowbitValue));
}

void SetFenwickCheckProperties(napi_env env, napi_value result, const FenwickDerived& derived)
{
    SetNamedBool(env, result, "matchesNaivePrefix", derived.matchesNaivePrefix);
    SetNamedBool(env, result, "matchesNaiveRange", derived.matchesNaiveRange);
    SetNamedBool(env, result, "matchesNaivePoint", derived.matchesNaivePoint);
    SetNamedBool(env, result, "buildAgrees", derived.buildAgrees);
    SetNamedBool(env, result, "updateRestores", derived.updateRestores);
    SetNamedBool(env, result, "allPrefixesMatch", derived.allPrefixesMatch);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

bool SetFenwickArrayProperties(napi_env env, napi_value result, const FenwickCaseSpec& spec,
    const FenwickOutcome& outcome)
{
    napi_value initial = BuildIntArray(env, spec.initial, spec.size);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "initial", initial), false);
    napi_value updated = BuildIntArray(env, spec.updated, spec.size);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "updated", updated), false);
    napi_value nodes = BuildIntArray(env, outcome.tree.nodes + K_FENWICK_INDEX_BASE, spec.size);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "treeNodes", nodes), false);
    napi_value prefixes = BuildIntArray(env, outcome.prefixSums, spec.size);
    return napi_set_named_property(env, result, "prefixSums", prefixes) == napi_ok;
}

napi_value BuildFenwickResult(napi_env env, const FenwickCaseSpec& spec, const FenwickOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_FENWICK_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_FENWICK_DOMAIN_LABEL);
    SetNamedString(env, result, "op", FenwickOpLabel(spec.op));
    SetNamedString(env, result, "description", FenwickOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "size", static_cast<int32_t>(spec.size));
    SetNamedInt32(env, result, "queryIndex", static_cast<int32_t>(spec.queryIndex));
    SetNamedInt32(env, result, "rangeLo", static_cast<int32_t>(spec.rangeLo));
    SetNamedInt32(env, result, "rangeHi", static_cast<int32_t>(spec.rangeHi));
    SetNamedInt32(env, result, "updateCount", static_cast<int32_t>(K_FENWICK_UPDATE_COUNT));
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.size <= K_FENWICK_CATEGORY_SMALL_MAX)
        ? K_FENWICK_CATEGORY_LABEL_SMALL : K_FENWICK_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_FENWICK_DIFFICULTY_LABEL);
    SetFenwickMetricProperties(env, result, outcome.derived);
    SetFenwickCheckProperties(env, result, outcome.derived);
    SetFenwickArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunFenwickCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_FENWICK_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid fenwick case");
        return nullptr;
    }
    const auto spec = GetFenwickCaseSpec(caseIndex);
    const FenwickOutcome outcome = SolveFenwick(spec);
    return BuildFenwickResult(env, spec, outcome);
}

}  // namespace

static napi_value InitFenwickSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_FENWICK_CASE_COUNT);
    exportNames.reserve(K_FENWICK_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_FENWICK_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testFenwickCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunFenwickCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_fenwickSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitFenwickSuite,
    .nm_modname = "fenwick_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterFenwickSuiteModule(void)
{
    napi_module_register(&g_fenwickSuiteModule);
}