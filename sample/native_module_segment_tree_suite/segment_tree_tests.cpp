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

// This suite exercises a segment tree supporting range sum, range minimum and
// point assignment. Each case cross-checks every possible query range against
// a naive scan, verifies the parent/child aggregation invariant at every
// internal node, and confirms that a rebuild is byte-identical. An inverted
// query range must be rejected rather than silently answered.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_SEG_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Tree Shape ---
constexpr size_t K_SEG_MAX_SIZE = 32;
constexpr size_t K_SEG_MAX_NODES = K_SEG_MAX_SIZE * 4;
constexpr size_t K_SEG_SIZE_CYCLE = 3;
constexpr size_t K_SEG_SIZE_SMALL = 8;
constexpr size_t K_SEG_SIZE_MEDIUM = 16;
constexpr size_t K_SEG_SIZE_LARGE = 32;
constexpr size_t K_SEG_SIZE_INDEX_SMALL = 0;
constexpr size_t K_SEG_SIZE_INDEX_MEDIUM = 1;
constexpr size_t K_SEG_ROOT_NODE = 1;
constexpr size_t K_SEG_CHILD_BASE = 2;

// --- Op Cycle ---
constexpr size_t K_SEG_OP_CYCLE = 3;
constexpr size_t K_SEG_OP_INDEX_SUM = 0;
constexpr size_t K_SEG_OP_INDEX_MIN = 1;
constexpr size_t K_SEG_OP_INDEX_POINT = 2;

// --- Value Generation ---
constexpr size_t K_VALUE_STEP = 11;
constexpr size_t K_VALUE_CASE_MIX = 31;
constexpr size_t K_VALUE_MODULUS = 47;
constexpr int32_t K_VALUE_OFFSET = 23;

// --- Update Sequence ---
constexpr size_t K_SEG_UPDATE_COUNT = 5;
constexpr size_t K_UPDATE_VALUE_STEP = 19;
constexpr size_t K_UPDATE_VALUE_MODULUS = 53;
constexpr int32_t K_UPDATE_VALUE_OFFSET = 26;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;
constexpr int32_t K_INT32_MAX = 0x7FFFFFFF;

// --- Size Category ---
constexpr size_t K_SEG_CATEGORY_SMALL_MAX = 8;
const char* const K_SEG_CATEGORY_LABEL_SMALL = "small";
const char* const K_SEG_CATEGORY_LABEL_LARGE = "large";
const char* const K_SEG_DIFFICULTY_LABEL = "logarithmic_range_query";

// --- Op Labels ---
const char* const K_SEG_OP_LABEL_SUM = "RANGE_SUM";
const char* const K_SEG_OP_LABEL_MIN = "RANGE_MIN";
const char* const K_SEG_OP_LABEL_POINT = "POINT_VALUE";

// --- Op Descriptions ---
const char* const K_SEG_OP_DESC_SUM = "sum over the query range after point assignments";
const char* const K_SEG_OP_DESC_MIN = "minimum over the query range after point assignments";
const char* const K_SEG_OP_DESC_POINT = "value stored at the query position after assignments";

// --- Domain & Category Labels ---
const char* const K_SEG_DOMAIN_LABEL = "range_structure";
const char* const K_SEG_CATEGORY_LABEL = "segment_tree";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class SegOp {
    RANGE_SUM,
    RANGE_MIN,
    POINT_VALUE,
};

struct SegmentNode {
    int32_t sum;
    int32_t min;
};

struct SegmentTree {
    size_t size;
    SegmentNode nodes[K_SEG_MAX_NODES];
};

struct SegCaseSpec {
    std::string name;
    SegOp op;
    size_t caseNumber;
    size_t size;
    size_t queryLo;
    size_t queryHi;
    size_t pointIndex;
    int32_t initial[K_SEG_MAX_SIZE];
    int32_t updated[K_SEG_MAX_SIZE];
    size_t updateIndex[K_SEG_UPDATE_COUNT];
    int32_t updateValue[K_SEG_UPDATE_COUNT];
};

struct SegDerived {
    int32_t rangeSum;
    int32_t rangeMin;
    int32_t pointValue;
    int32_t totalSum;
    int32_t globalMin;
    int32_t naiveSum;
    int32_t naiveMin;
    int32_t sumMaxError;
    int32_t minMaxError;
    int32_t structureMaxError;
    int32_t rebuildMaxError;
    size_t queryRangeCount;
    bool matchesNaiveSum;
    bool matchesNaiveMin;
    bool allRangesMatch;
    bool structureHolds;
    bool rebuildStable;
    bool invertedRangeRejected;
    bool outOfBoundsRejected;
    bool isSane;
};

struct SegOutcome {
    int32_t result;
    SegmentTree tree;
    SegDerived derived;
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

size_t ResolveSegSize(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_SEG_SIZE_CYCLE;
    if (cycle == K_SEG_SIZE_INDEX_SMALL) {
        return K_SEG_SIZE_SMALL;
    }
    if (cycle == K_SEG_SIZE_INDEX_MEDIUM) {
        return K_SEG_SIZE_MEDIUM;
    }
    return K_SEG_SIZE_LARGE;
}

SegOp ResolveSegOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_SEG_OP_CYCLE;
    if (cycle == K_SEG_OP_INDEX_SUM) {
        return SegOp::RANGE_SUM;
    }
    if (cycle == K_SEG_OP_INDEX_MIN) {
        return SegOp::RANGE_MIN;
    }
    return SegOp::POINT_VALUE;
}

SegCaseSpec GetSegCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    SegCaseSpec spec;
    spec.name = BuildIndexedName("segmentCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.size = ResolveSegSize(caseNumber);
    spec.queryLo = (caseNumber - K_FIRST_CASE_NUMBER) % spec.size;
    spec.queryHi = (spec.queryLo + caseNumber) % spec.size;
    if (spec.queryHi < spec.queryLo) {
        const size_t swap = spec.queryLo;
        spec.queryLo = spec.queryHi;
        spec.queryHi = swap;
    }
    spec.pointIndex = spec.queryHi;
    spec.op = ResolveSegOp(caseNumber);
    for (size_t i = 0; i < K_SEG_MAX_SIZE; i++) {
        spec.initial[i] = K_INT_ZERO;
        spec.updated[i] = K_INT_ZERO;
    }
    for (size_t i = 0; i < spec.size; i++) {
        const size_t mixed = i * K_VALUE_STEP + caseNumber * K_VALUE_CASE_MIX;
        spec.initial[i] = static_cast<int32_t>(mixed % K_VALUE_MODULUS) - K_VALUE_OFFSET;
        spec.updated[i] = spec.initial[i];
    }
    for (size_t k = 0; k < K_SEG_UPDATE_COUNT; k++) {
        const size_t step = k + K_SEG_ROOT_NODE;
        spec.updateIndex[k] = (caseNumber * step) % spec.size;
        spec.updateValue[k] = static_cast<int32_t>((step * K_UPDATE_VALUE_STEP) % K_UPDATE_VALUE_MODULUS) -
            K_UPDATE_VALUE_OFFSET;
        spec.updated[spec.updateIndex[k]] = spec.updateValue[k];
    }
    return spec;
}

const char* SegOpLabel(SegOp op)
{
    if (op == SegOp::RANGE_SUM) {
        return K_SEG_OP_LABEL_SUM;
    }
    if (op == SegOp::RANGE_MIN) {
        return K_SEG_OP_LABEL_MIN;
    }
    return K_SEG_OP_LABEL_POINT;
}

const char* SegOpDescription(SegOp op)
{
    if (op == SegOp::RANGE_SUM) {
        return K_SEG_OP_DESC_SUM;
    }
    if (op == SegOp::RANGE_MIN) {
        return K_SEG_OP_DESC_MIN;
    }
    return K_SEG_OP_DESC_POINT;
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

napi_value BuildNodeArray(napi_env env, const SegmentNode nodes[], size_t count)
{
    napi_value array = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, count, &array));
    for (size_t i = 0; i < count; i++) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, nodes[i].sum, &element));
        NAPI_CALL(env, napi_set_element(env, array, static_cast<uint32_t>(i), element));
    }
    return array;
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

// === Helpers: Integer Arithmetic ===

int32_t Abs32(int32_t value)
{
    return (value < K_INT_ZERO) ? -value : value;
}

int32_t Min32(int32_t left, int32_t right)
{
    return (left < right) ? left : right;
}

int32_t MaxError(int32_t current, int32_t diff)
{
    const int32_t absDiff = Abs32(diff);
    return (absDiff > current) ? absDiff : current;
}

// === Helpers: Segment Tree Operations ===

void SegReset(SegmentTree& tree, size_t size)
{
    tree.size = size;
    for (size_t i = 0; i < K_SEG_MAX_NODES; i++) {
        tree.nodes[i].sum = K_INT_ZERO;
        tree.nodes[i].min = K_INT32_MAX;
    }
}

void SegBuild(SegmentTree& tree, const int32_t values[], size_t node, size_t lo, size_t hi)
{
    if (lo == hi) {
        tree.nodes[node].sum = values[lo];
        tree.nodes[node].min = values[lo];
        return;
    }
    const size_t mid = (lo + hi) / K_SEG_CHILD_BASE;
    const size_t left = node * K_SEG_CHILD_BASE;
    SegBuild(tree, values, left, lo, mid);
    SegBuild(tree, values, left + K_SEG_ROOT_NODE, mid + K_SEG_ROOT_NODE, hi);
    tree.nodes[node].sum = tree.nodes[left].sum + tree.nodes[left + K_SEG_ROOT_NODE].sum;
    tree.nodes[node].min = Min32(tree.nodes[left].min, tree.nodes[left + K_SEG_ROOT_NODE].min);
}

void SegAssign(SegmentTree& tree, size_t node, size_t lo, size_t hi, size_t pos, int32_t value)
{
    if (lo == hi) {
        tree.nodes[node].sum = value;
        tree.nodes[node].min = value;
        return;
    }
    const size_t mid = (lo + hi) / K_SEG_CHILD_BASE;
    const size_t left = node * K_SEG_CHILD_BASE;
    if (pos <= mid) {
        SegAssign(tree, left, lo, mid, pos, value);
    } else {
        SegAssign(tree, left + K_SEG_ROOT_NODE, mid + K_SEG_ROOT_NODE, hi, pos, value);
    }
    tree.nodes[node].sum = tree.nodes[left].sum + tree.nodes[left + K_SEG_ROOT_NODE].sum;
    tree.nodes[node].min = Min32(tree.nodes[left].min, tree.nodes[left + K_SEG_ROOT_NODE].min);
}

int32_t SegQuerySum(const SegmentTree& tree, size_t node, size_t lo, size_t hi, size_t qlo, size_t qhi)
{
    if (qhi < lo || hi < qlo) {
        return K_INT_ZERO;
    }
    if (qlo <= lo && hi <= qhi) {
        return tree.nodes[node].sum;
    }
    const size_t mid = (lo + hi) / K_SEG_CHILD_BASE;
    const size_t left = node * K_SEG_CHILD_BASE;
    return SegQuerySum(tree, left, lo, mid, qlo, qhi) +
        SegQuerySum(tree, left + K_SEG_ROOT_NODE, mid + K_SEG_ROOT_NODE, hi, qlo, qhi);
}

int32_t SegQueryMin(const SegmentTree& tree, size_t node, size_t lo, size_t hi, size_t qlo, size_t qhi)
{
    if (qhi < lo || hi < qlo) {
        return K_INT32_MAX;
    }
    if (qlo <= lo && hi <= qhi) {
        return tree.nodes[node].min;
    }
    const size_t mid = (lo + hi) / K_SEG_CHILD_BASE;
    const size_t left = node * K_SEG_CHILD_BASE;
    return Min32(SegQueryMin(tree, left, lo, mid, qlo, qhi),
        SegQueryMin(tree, left + K_SEG_ROOT_NODE, mid + K_SEG_ROOT_NODE, hi, qlo, qhi));
}

bool SegRangeSum(const SegmentTree& tree, size_t qlo, size_t qhi, int32_t* out)
{
    if (qlo > qhi || qhi >= tree.size) {
        return false;
    }
    *out = SegQuerySum(tree, K_SEG_ROOT_NODE, 0, tree.size - K_SEG_ROOT_NODE, qlo, qhi);
    return true;
}

// === Helpers: Naive Reference & Structural Checks ===

int32_t NaiveRangeSum(const int32_t values[], size_t lo, size_t hi)
{
    int32_t sum = K_INT_ZERO;
    for (size_t i = lo; i <= hi; i++) {
        sum += values[i];
    }
    return sum;
}

int32_t NaiveRangeMin(const int32_t values[], size_t lo, size_t hi)
{
    int32_t best = K_INT32_MAX;
    for (size_t i = lo; i <= hi; i++) {
        best = Min32(best, values[i]);
    }
    return best;
}

void CrossCheckAllRanges(const SegmentTree& tree, const int32_t values[], SegDerived& derived)
{
    int32_t sumWorst = K_INT_ZERO;
    int32_t minWorst = K_INT_ZERO;
    size_t ranges = 0;
    for (size_t lo = 0; lo < tree.size; lo++) {
        for (size_t hi = lo; hi < tree.size; hi++) {
            const int32_t gotSum = SegQuerySum(tree, K_SEG_ROOT_NODE, 0, tree.size - K_SEG_ROOT_NODE, lo, hi);
            const int32_t gotMin = SegQueryMin(tree, K_SEG_ROOT_NODE, 0, tree.size - K_SEG_ROOT_NODE, lo, hi);
            sumWorst = MaxError(sumWorst, gotSum - NaiveRangeSum(values, lo, hi));
            minWorst = MaxError(minWorst, gotMin - NaiveRangeMin(values, lo, hi));
            ranges++;
        }
    }
    derived.sumMaxError = sumWorst;
    derived.minMaxError = minWorst;
    derived.queryRangeCount = ranges;
}

int32_t SegStructureError(const SegmentTree& tree, size_t node, size_t lo, size_t hi)
{
    if (lo == hi) {
        return K_INT_ZERO;
    }
    const size_t mid = (lo + hi) / K_SEG_CHILD_BASE;
    const size_t left = node * K_SEG_CHILD_BASE;
    const size_t right = left + K_SEG_ROOT_NODE;
    int32_t worst = MaxError(K_INT_ZERO,
        tree.nodes[node].sum - (tree.nodes[left].sum + tree.nodes[right].sum));
    worst = MaxError(worst, tree.nodes[node].min - Min32(tree.nodes[left].min, tree.nodes[right].min));
    worst = MaxError(worst, SegStructureError(tree, left, lo, mid));
    return MaxError(worst, SegStructureError(tree, right, mid + K_SEG_ROOT_NODE, hi));
}

int32_t SegRebuildError(const SegCaseSpec& spec, const SegmentTree& tree)
{
    SegmentTree rebuilt;
    SegReset(rebuilt, spec.size);
    SegBuild(rebuilt, spec.updated, K_SEG_ROOT_NODE, 0, spec.size - K_SEG_ROOT_NODE);
    int32_t worst = K_INT_ZERO;
    for (size_t i = 0; i < K_SEG_MAX_NODES; i++) {
        worst = MaxError(worst, tree.nodes[i].sum - rebuilt.nodes[i].sum);
        worst = MaxError(worst, tree.nodes[i].min - rebuilt.nodes[i].min);
    }
    return worst;
}

// === Helpers: Derived Metrics ===

void ComputeSegQueries(const SegCaseSpec& spec, SegOutcome& outcome)
{
    SegDerived& derived = outcome.derived;
    const size_t last = spec.size - K_SEG_ROOT_NODE;
    derived.rangeSum = SegQuerySum(outcome.tree, K_SEG_ROOT_NODE, 0, last, spec.queryLo, spec.queryHi);
    derived.rangeMin = SegQueryMin(outcome.tree, K_SEG_ROOT_NODE, 0, last, spec.queryLo, spec.queryHi);
    derived.pointValue = spec.updated[spec.pointIndex];
    derived.totalSum = outcome.tree.nodes[K_SEG_ROOT_NODE].sum;
    derived.globalMin = outcome.tree.nodes[K_SEG_ROOT_NODE].min;
    derived.naiveSum = NaiveRangeSum(spec.updated, spec.queryLo, spec.queryHi);
    derived.naiveMin = NaiveRangeMin(spec.updated, spec.queryLo, spec.queryHi);
}

void ComputeSegErrors(const SegCaseSpec& spec, SegOutcome& outcome)
{
    SegDerived& derived = outcome.derived;
    CrossCheckAllRanges(outcome.tree, spec.updated, derived);
    derived.structureMaxError =
        SegStructureError(outcome.tree, K_SEG_ROOT_NODE, 0, spec.size - K_SEG_ROOT_NODE);
    derived.rebuildMaxError = SegRebuildError(spec, outcome.tree);
    int32_t sink = K_INT_ZERO;
    const size_t last = spec.size - K_SEG_ROOT_NODE;
    derived.invertedRangeRejected = !SegRangeSum(outcome.tree, last, 0, &sink);
    derived.outOfBoundsRejected = !SegRangeSum(outcome.tree, 0, spec.size, &sink);
}

void FinalizeSegChecks(SegDerived& derived)
{
    derived.matchesNaiveSum = derived.rangeSum == derived.naiveSum;
    derived.matchesNaiveMin = derived.rangeMin == derived.naiveMin;
    derived.allRangesMatch = (derived.sumMaxError == K_INT_ZERO) && (derived.minMaxError == K_INT_ZERO);
    derived.structureHolds = derived.structureMaxError == K_INT_ZERO;
    derived.rebuildStable = derived.rebuildMaxError == K_INT_ZERO;
    derived.isSane = derived.matchesNaiveSum && derived.matchesNaiveMin && derived.allRangesMatch &&
        derived.structureHolds && derived.rebuildStable && derived.invertedRangeRejected &&
        derived.outOfBoundsRejected;
}

int32_t ResolveSegResult(SegOp op, const SegDerived& derived)
{
    if (op == SegOp::RANGE_SUM) {
        return derived.rangeSum;
    }
    if (op == SegOp::RANGE_MIN) {
        return derived.rangeMin;
    }
    return derived.pointValue;
}

SegOutcome SolveSeg(const SegCaseSpec& spec)
{
    SegOutcome outcome;
    SegReset(outcome.tree, spec.size);
    SegBuild(outcome.tree, spec.initial, K_SEG_ROOT_NODE, 0, spec.size - K_SEG_ROOT_NODE);
    for (size_t k = 0; k < K_SEG_UPDATE_COUNT; k++) {
        SegAssign(outcome.tree, K_SEG_ROOT_NODE, 0, spec.size - K_SEG_ROOT_NODE,
            spec.updateIndex[k], spec.updateValue[k]);
    }
    ComputeSegQueries(spec, outcome);
    ComputeSegErrors(spec, outcome);
    FinalizeSegChecks(outcome.derived);
    outcome.result = ResolveSegResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetSegMetricProperties(napi_env env, napi_value result, const SegDerived& derived)
{
    SetNamedInt32(env, result, "rangeSum", derived.rangeSum);
    SetNamedInt32(env, result, "rangeMin", derived.rangeMin);
    SetNamedInt32(env, result, "pointValue", derived.pointValue);
    SetNamedInt32(env, result, "totalSum", derived.totalSum);
    SetNamedInt32(env, result, "globalMin", derived.globalMin);
    SetNamedInt32(env, result, "naiveSum", derived.naiveSum);
    SetNamedInt32(env, result, "naiveMin", derived.naiveMin);
    SetNamedInt32(env, result, "sumMaxError", derived.sumMaxError);
    SetNamedInt32(env, result, "minMaxError", derived.minMaxError);
    SetNamedInt32(env, result, "structureMaxError", derived.structureMaxError);
    SetNamedInt32(env, result, "rebuildMaxError", derived.rebuildMaxError);
    SetNamedInt32(env, result, "queryRangeCount", static_cast<int32_t>(derived.queryRangeCount));
}

void SetSegCheckProperties(napi_env env, napi_value result, const SegDerived& derived)
{
    SetNamedBool(env, result, "matchesNaiveSum", derived.matchesNaiveSum);
    SetNamedBool(env, result, "matchesNaiveMin", derived.matchesNaiveMin);
    SetNamedBool(env, result, "allRangesMatch", derived.allRangesMatch);
    SetNamedBool(env, result, "structureHolds", derived.structureHolds);
    SetNamedBool(env, result, "rebuildStable", derived.rebuildStable);
    SetNamedBool(env, result, "invertedRangeRejected", derived.invertedRangeRejected);
    SetNamedBool(env, result, "outOfBoundsRejected", derived.outOfBoundsRejected);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

napi_value BuildSegResult(napi_env env, const SegCaseSpec& spec, const SegOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_SEG_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_SEG_DOMAIN_LABEL);
    SetNamedString(env, result, "op", SegOpLabel(spec.op));
    SetNamedString(env, result, "description", SegOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "size", static_cast<int32_t>(spec.size));
    SetNamedInt32(env, result, "queryLo", static_cast<int32_t>(spec.queryLo));
    SetNamedInt32(env, result, "queryHi", static_cast<int32_t>(spec.queryHi));
    SetNamedInt32(env, result, "updateCount", static_cast<int32_t>(K_SEG_UPDATE_COUNT));
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.size <= K_SEG_CATEGORY_SMALL_MAX)
        ? K_SEG_CATEGORY_LABEL_SMALL : K_SEG_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_SEG_DIFFICULTY_LABEL);
    SetSegMetricProperties(env, result, outcome.derived);
    SetSegCheckProperties(env, result, outcome.derived);
    napi_value initial = BuildIntArray(env, spec.initial, spec.size);
    NAPI_CALL(env, napi_set_named_property(env, result, "initial", initial));
    napi_value updated = BuildIntArray(env, spec.updated, spec.size);
    NAPI_CALL(env, napi_set_named_property(env, result, "updated", updated));
    napi_value sums = BuildNodeArray(env, outcome.tree.nodes, spec.size * K_SEG_CHILD_BASE);
    NAPI_CALL(env, napi_set_named_property(env, result, "nodeSums", sums));
    return result;
}

// === Test Entry ===

static napi_value RunSegCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_SEG_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid segment case");
        return nullptr;
    }
    const auto spec = GetSegCaseSpec(caseIndex);
    const SegOutcome outcome = SolveSeg(spec);
    return BuildSegResult(env, spec, outcome);
}

}  // namespace

static napi_value InitSegmentTreeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_SEG_CASE_COUNT);
    exportNames.reserve(K_SEG_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_SEG_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testSegmentTreeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunSegCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_segmentTreeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitSegmentTreeSuite,
    .nm_modname = "segment_tree_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterSegmentTreeSuiteModule(void)
{
    napi_module_register(&g_segmentTreeSuiteModule);
}