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

// This suite exercises an array-backed binary min-heap with explicit sift-up
// and sift-down. Each case pushes a deterministic value sequence, checks the
// heap property after every push and every pop, then drains the heap and
// compares the pop sequence against an independent insertion sort. Duplicate
// values must survive as a multiset, and popping an empty heap or pushing into
// a full heap must be rejected.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_HEAP_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Value Sequence Cycle ---
constexpr size_t K_HEAP_MAX_SIZE = 24;
constexpr size_t K_HEAP_COUNT_CYCLE = 3;
constexpr size_t K_HEAP_COUNT_BASE = 16;
constexpr size_t K_HEAP_COUNT_STEP = 4;

// --- Op Cycle ---
constexpr size_t K_HEAP_OP_CYCLE = 3;
constexpr size_t K_HEAP_OP_INDEX_PEEK = 0;
constexpr size_t K_HEAP_OP_INDEX_POP_AT = 1;

// --- Value Generation ---
constexpr size_t K_HEAP_VALUE_STEP = 7;
constexpr size_t K_HEAP_VALUE_MIX = 11;
constexpr size_t K_HEAP_VALUE_MODULUS = 19;
constexpr int32_t K_HEAP_VALUE_OFFSET = 9;
constexpr size_t K_HEAP_POP_MIX = 5;

// --- Heap Indexing ---
constexpr size_t K_HEAP_ROOT_INDEX = 0;
constexpr size_t K_HEAP_PARENT_DIVISOR = 2;
constexpr size_t K_HEAP_CHILD_MULTIPLIER = 2;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;

// --- Size Category & Difficulty ---
constexpr size_t K_HEAP_CATEGORY_SMALL_MAX = 16;
const char* const K_HEAP_CATEGORY_LABEL_SMALL = "small";
const char* const K_HEAP_CATEGORY_LABEL_LARGE = "large";
const char* const K_HEAP_DIFFICULTY_LABEL = "sift_heap_sort";

// --- Op Labels ---
const char* const K_HEAP_OP_LABEL_PEEK = "PEEK_VALUE";
const char* const K_HEAP_OP_LABEL_POP_AT = "POP_AT";
const char* const K_HEAP_OP_LABEL_SIZE = "HEAP_SIZE";

// --- Op Descriptions ---
const char* const K_HEAP_OP_DESC_PEEK = "minimum value before any pop";
const char* const K_HEAP_OP_DESC_POP_AT = "value popped at the query step";
const char* const K_HEAP_OP_DESC_SIZE = "heap size after the query number of pops";

// --- Domain & Category Labels ---
const char* const K_HEAP_DOMAIN_LABEL = "priority_queue";
const char* const K_HEAP_CATEGORY_LABEL = "binary_min_heap";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class HeapOp {
    PEEK_VALUE,
    POP_AT,
    HEAP_SIZE,
};

struct HeapCaseSpec {
    std::string name;
    HeapOp op;
    size_t caseNumber;
    size_t valueCount;
    size_t queryStep;
    size_t queryPopCount;
    int32_t values[K_HEAP_MAX_SIZE];
};

struct MinHeap {
    size_t size;
    int32_t data[K_HEAP_MAX_SIZE];
};

struct HeapDerived {
    int32_t peekValue;
    int32_t popAtValue;
    int32_t sizeAfterQueryPops;
    int32_t popMaxError;
    int32_t propertyViolations;
    int32_t duplicateCount;
    int32_t minValue;
    int32_t maxValue;
    int32_t inputSum;
    int32_t poppedSum;
    bool popSequenceSorted;
    bool peekMatchesMin;
    bool heapPropertyHolds;
    bool sizeAccountingHolds;
    bool emptyPopRejected;
    bool fullPushRejected;
    bool duplicatesPreserved;
    bool sumsMatch;
    bool isSane;
};

struct HeapOutcome {
    int32_t result;
    int32_t heapSnapshot[K_HEAP_MAX_SIZE];
    int32_t popped[K_HEAP_MAX_SIZE];
    int32_t sorted[K_HEAP_MAX_SIZE];
    HeapDerived derived;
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

HeapOp ResolveHeapOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_HEAP_OP_CYCLE;
    if (cycle == K_HEAP_OP_INDEX_PEEK) {
        return HeapOp::PEEK_VALUE;
    }
    if (cycle == K_HEAP_OP_INDEX_POP_AT) {
        return HeapOp::POP_AT;
    }
    return HeapOp::HEAP_SIZE;
}

HeapCaseSpec GetHeapCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    HeapCaseSpec spec;
    spec.name = BuildIndexedName("heapCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.valueCount = K_HEAP_COUNT_BASE + (caseNumber % K_HEAP_COUNT_CYCLE) * K_HEAP_COUNT_STEP;
    spec.op = ResolveHeapOp(caseNumber);
    spec.queryStep = caseNumber % spec.valueCount;
    spec.queryPopCount = (caseNumber * K_HEAP_POP_MIX) % (spec.valueCount + 1);
    for (size_t i = 0; i < K_HEAP_MAX_SIZE; i++) {
        const size_t mixed = (i * K_HEAP_VALUE_STEP + caseNumber * K_HEAP_VALUE_MIX) % K_HEAP_VALUE_MODULUS;
        spec.values[i] = static_cast<int32_t>(mixed) - K_HEAP_VALUE_OFFSET;
    }
    return spec;
}

const char* HeapOpLabel(HeapOp op)
{
    if (op == HeapOp::PEEK_VALUE) {
        return K_HEAP_OP_LABEL_PEEK;
    }
    if (op == HeapOp::POP_AT) {
        return K_HEAP_OP_LABEL_POP_AT;
    }
    return K_HEAP_OP_LABEL_SIZE;
}

const char* HeapOpDescription(HeapOp op)
{
    if (op == HeapOp::PEEK_VALUE) {
        return K_HEAP_OP_DESC_PEEK;
    }
    if (op == HeapOp::POP_AT) {
        return K_HEAP_OP_DESC_POP_AT;
    }
    return K_HEAP_OP_DESC_SIZE;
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

// === Helpers: Sift Operations ===

void SiftUp(int32_t data[], size_t index)
{
    size_t child = index;
    while (child > K_HEAP_ROOT_INDEX) {
        const size_t parent = (child - 1) / K_HEAP_PARENT_DIVISOR;
        if (data[parent] <= data[child]) {
            break;
        }
        const int32_t tmp = data[parent];
        data[parent] = data[child];
        data[child] = tmp;
        child = parent;
    }
}

void SiftDown(int32_t data[], size_t size, size_t index)
{
    size_t parent = index;
    while (parent < size) {
        const size_t left = parent * K_HEAP_CHILD_MULTIPLIER + 1;
        if (left >= size) {
            break;
        }
        const size_t right = left + 1;
        size_t smallest = parent;
        if (data[left] < data[smallest]) {
            smallest = left;
        }
        if (right < size && data[right] < data[smallest]) {
            smallest = right;
        }
        if (smallest == parent) {
            break;
        }
        const int32_t tmp = data[parent];
        data[parent] = data[smallest];
        data[smallest] = tmp;
        parent = smallest;
    }
}

bool HeapPush(MinHeap& heap, int32_t value)
{
    if (heap.size >= K_HEAP_MAX_SIZE) {
        return false;
    }
    heap.data[heap.size] = value;
    SiftUp(heap.data, heap.size);
    heap.size++;
    return true;
}

bool HeapPop(MinHeap& heap, int32_t* value)
{
    if (heap.size == 0) {
        return false;
    }
    *value = heap.data[K_HEAP_ROOT_INDEX];
    heap.size--;
    if (heap.size > 0) {
        heap.data[K_HEAP_ROOT_INDEX] = heap.data[heap.size];
        SiftDown(heap.data, heap.size, K_HEAP_ROOT_INDEX);
    }
    return true;
}

int32_t CountPropertyViolations(const MinHeap& heap)
{
    int32_t violations = K_INT_ZERO;
    for (size_t i = 1; i < heap.size; i++) {
        if (heap.data[(i - 1) / K_HEAP_PARENT_DIVISOR] > heap.data[i]) {
            violations++;
        }
    }
    return violations;
}

// === Helpers: Reference Sort & Multiset Checks ===

void InsertionSort(const int32_t source[], int32_t target[], size_t count)
{
    for (size_t i = 0; i < count; i++) {
        target[i] = source[i];
    }
    for (size_t i = 1; i < count; i++) {
        const int32_t value = target[i];
        size_t j = i;
        while (j > 0 && target[j - 1] > value) {
            target[j] = target[j - 1];
            j--;
        }
        target[j] = value;
    }
}

int32_t MaxAbsDiff(const int32_t left[], const int32_t right[], size_t count)
{
    int32_t worst = K_INT_ZERO;
    for (size_t i = 0; i < count; i++) {
        const int32_t diff = (left[i] > right[i]) ? left[i] - right[i] : right[i] - left[i];
        if (diff > worst) {
            worst = diff;
        }
    }
    return worst;
}

int32_t SumValues(const int32_t values[], size_t count)
{
    int32_t sum = K_INT_ZERO;
    for (size_t i = 0; i < count; i++) {
        sum += values[i];
    }
    return sum;
}

int32_t CountDistinct(const int32_t values[], size_t count)
{
    int32_t distinct = K_INT_ZERO;
    for (size_t i = 0; i < count; i++) {
        bool seen = false;
        for (size_t j = 0; j < i; j++) {
            if (values[j] == values[i]) {
                seen = true;
            }
        }
        if (!seen) {
            distinct++;
        }
    }
    return distinct;
}

bool MultisetsMatch(const int32_t left[], const int32_t right[], size_t count)
{
    for (size_t i = 0; i < count; i++) {
        int32_t leftCount = K_INT_ZERO;
        int32_t rightCount = K_INT_ZERO;
        for (size_t j = 0; j < count; j++) {
            if (left[j] == left[i]) {
                leftCount++;
            }
            if (right[j] == left[i]) {
                rightCount++;
            }
        }
        if (leftCount != rightCount) {
            return false;
        }
    }
    return true;
}

bool VerifyCapacityLimit()
{
    MinHeap heap = {};
    for (size_t i = 0; i < K_HEAP_MAX_SIZE; i++) {
        if (!HeapPush(heap, static_cast<int32_t>(i))) {
            return false;
        }
    }
    if (HeapPush(heap, K_INT_ZERO)) {
        return false;
    }
    int32_t sink = K_INT_ZERO;
    for (size_t i = 0; i < K_HEAP_MAX_SIZE; i++) {
        if (!HeapPop(heap, &sink)) {
            return false;
        }
    }
    return !HeapPop(heap, &sink);
}

// === Helpers: Derived Metrics ===

int32_t BuildHeap(const HeapCaseSpec& spec, MinHeap& heap, int32_t snapshot[])
{
    int32_t violations = K_INT_ZERO;
    for (size_t i = 0; i < spec.valueCount; i++) {
        HeapPush(heap, spec.values[i]);
        violations += CountPropertyViolations(heap);
    }
    for (size_t i = 0; i < spec.valueCount; i++) {
        snapshot[i] = heap.data[i];
    }
    return violations;
}

int32_t DrainHeap(const HeapCaseSpec& spec, MinHeap& heap, HeapOutcome& outcome)
{
    int32_t violations = K_INT_ZERO;
    outcome.derived.sizeAfterQueryPops = static_cast<int32_t>(spec.valueCount);
    for (size_t i = 0; i < spec.valueCount; i++) {
        int32_t value = K_INT_ZERO;
        HeapPop(heap, &value);
        outcome.popped[i] = value;
        violations += CountPropertyViolations(heap);
        if (i + 1 == spec.queryPopCount) {
            outcome.derived.sizeAfterQueryPops = static_cast<int32_t>(heap.size);
        }
    }
    int32_t sink = K_INT_ZERO;
    outcome.derived.emptyPopRejected = !HeapPop(heap, &sink);
    return violations;
}

void ComputeHeapMetrics(const HeapCaseSpec& spec, HeapOutcome& outcome)
{
    HeapDerived& derived = outcome.derived;
    InsertionSort(spec.values, outcome.sorted, spec.valueCount);
    derived.peekValue = outcome.heapSnapshot[K_HEAP_ROOT_INDEX];
    derived.popAtValue = outcome.popped[spec.queryStep];
    derived.popMaxError = MaxAbsDiff(outcome.popped, outcome.sorted, spec.valueCount);
    derived.minValue = outcome.sorted[K_HEAP_ROOT_INDEX];
    derived.maxValue = outcome.sorted[spec.valueCount - 1];
    derived.inputSum = SumValues(spec.values, spec.valueCount);
    derived.poppedSum = SumValues(outcome.popped, spec.valueCount);
    derived.duplicateCount = static_cast<int32_t>(spec.valueCount) - CountDistinct(spec.values, spec.valueCount);
    derived.duplicatesPreserved = MultisetsMatch(spec.values, outcome.popped, spec.valueCount);
}

void FinalizeHeapChecks(const HeapCaseSpec& spec, const MinHeap& heap, HeapDerived& derived)
{
    derived.popSequenceSorted = derived.popMaxError == K_INT_ZERO;
    derived.peekMatchesMin = derived.peekValue == derived.minValue;
    derived.heapPropertyHolds = derived.propertyViolations == K_INT_ZERO;
    derived.sizeAccountingHolds = heap.size == 0 &&
        derived.sizeAfterQueryPops == static_cast<int32_t>(spec.valueCount - spec.queryPopCount);
    derived.fullPushRejected = VerifyCapacityLimit();
    derived.sumsMatch = derived.inputSum == derived.poppedSum;
    derived.isSane = derived.popSequenceSorted && derived.peekMatchesMin && derived.heapPropertyHolds &&
        derived.sizeAccountingHolds && derived.emptyPopRejected && derived.fullPushRejected &&
        derived.duplicatesPreserved && derived.sumsMatch;
}

int32_t ResolveHeapResult(HeapOp op, const HeapDerived& derived)
{
    if (op == HeapOp::PEEK_VALUE) {
        return derived.peekValue;
    }
    if (op == HeapOp::POP_AT) {
        return derived.popAtValue;
    }
    return derived.sizeAfterQueryPops;
}

HeapOutcome SolveHeap(const HeapCaseSpec& spec)
{
    MinHeap heap = {};
    HeapOutcome outcome;
    outcome.derived.propertyViolations = BuildHeap(spec, heap, outcome.heapSnapshot);
    outcome.derived.propertyViolations += DrainHeap(spec, heap, outcome);
    ComputeHeapMetrics(spec, outcome);
    FinalizeHeapChecks(spec, heap, outcome.derived);
    outcome.result = ResolveHeapResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetHeapMetricProperties(napi_env env, napi_value result, const HeapDerived& derived)
{
    SetNamedInt32(env, result, "peekValue", derived.peekValue);
    SetNamedInt32(env, result, "popAtValue", derived.popAtValue);
    SetNamedInt32(env, result, "sizeAfterQueryPops", derived.sizeAfterQueryPops);
    SetNamedInt32(env, result, "popMaxError", derived.popMaxError);
    SetNamedInt32(env, result, "propertyViolations", derived.propertyViolations);
    SetNamedInt32(env, result, "duplicateCount", derived.duplicateCount);
    SetNamedInt32(env, result, "minValue", derived.minValue);
    SetNamedInt32(env, result, "maxValue", derived.maxValue);
    SetNamedInt32(env, result, "inputSum", derived.inputSum);
    SetNamedInt32(env, result, "poppedSum", derived.poppedSum);
}

void SetHeapCheckProperties(napi_env env, napi_value result, const HeapDerived& derived)
{
    SetNamedBool(env, result, "popSequenceSorted", derived.popSequenceSorted);
    SetNamedBool(env, result, "peekMatchesMin", derived.peekMatchesMin);
    SetNamedBool(env, result, "heapPropertyHolds", derived.heapPropertyHolds);
    SetNamedBool(env, result, "sizeAccountingHolds", derived.sizeAccountingHolds);
    SetNamedBool(env, result, "emptyPopRejected", derived.emptyPopRejected);
    SetNamedBool(env, result, "fullPushRejected", derived.fullPushRejected);
    SetNamedBool(env, result, "duplicatesPreserved", derived.duplicatesPreserved);
    SetNamedBool(env, result, "sumsMatch", derived.sumsMatch);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

bool SetHeapArrayProperties(napi_env env, napi_value result, const HeapCaseSpec& spec,
    const HeapOutcome& outcome)
{
    napi_value values = BuildIntArray(env, spec.values, spec.valueCount);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "values", values), false);
    napi_value snapshot = BuildIntArray(env, outcome.heapSnapshot, spec.valueCount);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "heapSnapshot", snapshot), false);
    napi_value popped = BuildIntArray(env, outcome.popped, spec.valueCount);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "popped", popped), false);
    napi_value sorted = BuildIntArray(env, outcome.sorted, spec.valueCount);
    return napi_set_named_property(env, result, "sorted", sorted) == napi_ok;
}

napi_value BuildHeapResult(napi_env env, const HeapCaseSpec& spec, const HeapOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_HEAP_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_HEAP_DOMAIN_LABEL);
    SetNamedString(env, result, "op", HeapOpLabel(spec.op));
    SetNamedString(env, result, "description", HeapOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "valueCount", static_cast<int32_t>(spec.valueCount));
    SetNamedInt32(env, result, "queryStep", static_cast<int32_t>(spec.queryStep));
    SetNamedInt32(env, result, "queryPopCount", static_cast<int32_t>(spec.queryPopCount));
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.valueCount <= K_HEAP_CATEGORY_SMALL_MAX)
        ? K_HEAP_CATEGORY_LABEL_SMALL : K_HEAP_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_HEAP_DIFFICULTY_LABEL);
    SetHeapMetricProperties(env, result, outcome.derived);
    SetHeapCheckProperties(env, result, outcome.derived);
    SetHeapArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunHeapCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_HEAP_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid heap case");
        return nullptr;
    }
    const auto spec = GetHeapCaseSpec(caseIndex);
    const HeapOutcome outcome = SolveHeap(spec);
    return BuildHeapResult(env, spec, outcome);
}

}  // namespace

static napi_value InitHeapSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_HEAP_CASE_COUNT);
    exportNames.reserve(K_HEAP_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_HEAP_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testHeapCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunHeapCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_heapSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitHeapSuite,
    .nm_modname = "heap_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterHeapSuiteModule(void)
{
    napi_module_register(&g_heapSuiteModule);
}
