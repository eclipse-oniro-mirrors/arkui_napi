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

// This suite exercises a fixed-capacity LRU cache over deterministic integer
// operation streams mixing hot keys with cold one-shot keys. Each case checks
// the move-to-front ordered-array cache against an independent last-use
// timestamp model: contents, recency order and hit/miss/eviction/update counts
// must agree, capacity must never overflow, and evicted or never-inserted keys
// must be reported absent.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_LRU_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Capacity Cycle ---
constexpr size_t K_LRU_MAX_CAPACITY = 8;
constexpr size_t K_LRU_CAPACITY_CYCLE = 3;
constexpr size_t K_LRU_CAPACITY_SMALL = 4;
constexpr size_t K_LRU_CAPACITY_STEP = 2;

// --- Op Cycle ---
constexpr size_t K_LRU_OP_CYCLE = 3;
constexpr size_t K_LRU_OP_INDEX_LOOKUP = 0;
constexpr size_t K_LRU_OP_INDEX_EVICTION = 1;

// --- Operation Stream ---
constexpr size_t K_LRU_MAX_OPS = 28;
constexpr size_t K_LRU_KIND_CYCLE = 3;
constexpr size_t K_LRU_GET_KIND_REMAINDER = 2;
constexpr int32_t K_LRU_KIND_PUT = 0;
constexpr int32_t K_LRU_KIND_GET = 1;
constexpr size_t K_LRU_COLD_CYCLE = 4;
constexpr size_t K_LRU_HOT_SPAN = 4;
constexpr size_t K_LRU_COLD_SPAN = 10;
constexpr size_t K_LRU_KEY_STEP = 3;
constexpr size_t K_LRU_KEY_MIX = 7;
constexpr size_t K_LRU_KEY_MODULUS = 14;
constexpr size_t K_LRU_VALUE_STEP = 11;
constexpr size_t K_LRU_VALUE_MODULUS = 100;
constexpr int32_t K_LRU_VALUE_BASE = 10;
constexpr size_t K_LRU_QUERY_MIX = 4;
constexpr int32_t K_LRU_ABSENT = -1;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_MINUS_ONE = -1;

// --- Capacity Category & Difficulty ---
constexpr size_t K_LRU_CATEGORY_SMALL_MAX = 4;
const char* const K_LRU_CATEGORY_LABEL_SMALL = "small";
const char* const K_LRU_CATEGORY_LABEL_LARGE = "large";
const char* const K_LRU_DIFFICULTY_LABEL = "ordered_array_lru";

// --- Op Labels ---
const char* const K_LRU_OP_LABEL_LOOKUP = "LOOKUP_VALUE";
const char* const K_LRU_OP_LABEL_EVICTION = "EVICTION_COUNT";
const char* const K_LRU_OP_LABEL_HIT = "HIT_COUNT";

// --- Op Descriptions ---
const char* const K_LRU_OP_DESC_LOOKUP = "value of the query key in the final cache, -1 when absent";
const char* const K_LRU_OP_DESC_EVICTION = "number of tail evictions over the operation stream";
const char* const K_LRU_OP_DESC_HIT = "number of get hits over the operation stream";

// --- Domain & Category Labels ---
const char* const K_LRU_DOMAIN_LABEL = "cache_eviction";
const char* const K_LRU_CATEGORY_LABEL = "lru_cache";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class LruOp {
    LOOKUP_VALUE,
    EVICTION_COUNT,
    HIT_COUNT,
};

struct LruCaseSpec {
    std::string name;
    LruOp op;
    size_t caseNumber;
    size_t capacity;
    int32_t queryKey;
    int32_t kinds[K_LRU_MAX_OPS];
    int32_t keys[K_LRU_MAX_OPS];
    int32_t values[K_LRU_MAX_OPS];
};

struct LruCache {
    size_t capacity;
    size_t size;
    int32_t keys[K_LRU_MAX_CAPACITY];
    int32_t values[K_LRU_MAX_CAPACITY];
    int32_t hitCount;
    int32_t missCount;
    int32_t evictionCount;
    int32_t updateCount;
    int32_t capacityViolations;
    int32_t updateSizeViolations;
    int32_t evictedKeys[K_LRU_MAX_OPS];
};

struct LruReference {
    size_t capacity;
    size_t count;
    bool present[K_LRU_KEY_MODULUS];
    int32_t values[K_LRU_KEY_MODULUS];
    size_t lastUse[K_LRU_KEY_MODULUS];
    int32_t hitCount;
    int32_t missCount;
    int32_t evictionCount;
    int32_t updateCount;
};

struct LruDerived {
    int32_t hitCount;
    int32_t missCount;
    int32_t evictionCount;
    int32_t updateCount;
    int32_t finalSize;
    int32_t lookupValue;
    int32_t contentsMaxError;
    int32_t evictedAbsentKey;
    int32_t neverInsertedKey;
    bool contentsMatchReference;
    bool orderMatchesReference;
    bool countsMatchReference;
    bool capacityRespected;
    bool updatesPreserveSize;
    bool evictedKeyAbsent;
    bool neverInsertedAbsent;
    bool lookupMatchesReference;
    bool isSane;
};

struct LruOutcome {
    int32_t result;
    int32_t finalKeys[K_LRU_MAX_CAPACITY];
    int32_t finalValues[K_LRU_MAX_CAPACITY];
    LruDerived derived;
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

LruOp ResolveLruOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_LRU_OP_CYCLE;
    if (cycle == K_LRU_OP_INDEX_LOOKUP) {
        return LruOp::LOOKUP_VALUE;
    }
    if (cycle == K_LRU_OP_INDEX_EVICTION) {
        return LruOp::EVICTION_COUNT;
    }
    return LruOp::HIT_COUNT;
}

LruCaseSpec GetLruCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    LruCaseSpec spec;
    spec.name = BuildIndexedName("lruCase", caseNumber);
    spec.caseNumber = caseNumber;
    const size_t capacityCycle = (caseNumber / K_LRU_OP_CYCLE) % K_LRU_CAPACITY_CYCLE;
    spec.capacity = K_LRU_CAPACITY_SMALL + capacityCycle * K_LRU_CAPACITY_STEP;
    spec.op = ResolveLruOp(caseNumber);
    spec.queryKey = static_cast<int32_t>((caseNumber * K_LRU_QUERY_MIX) % K_LRU_KEY_MODULUS);
    for (size_t i = 0; i < K_LRU_MAX_OPS; i++) {
        const bool isGet = (i % K_LRU_KIND_CYCLE) == K_LRU_GET_KIND_REMAINDER;
        spec.kinds[i] = isGet ? K_LRU_KIND_GET : K_LRU_KIND_PUT;
        const size_t hotKey = (i / K_LRU_KIND_CYCLE + caseNumber) % K_LRU_HOT_SPAN;
        const size_t coldKey =
            K_LRU_HOT_SPAN + ((i / K_LRU_COLD_CYCLE) * K_LRU_KEY_STEP + caseNumber * K_LRU_KEY_MIX) % K_LRU_COLD_SPAN;
        spec.keys[i] = static_cast<int32_t(((i % K_LRU_COLD_CYCLE) == 0) ? coldKey : hotKey);
        spec.values[i] =
            static_cast<int32_t>((i * K_LRU_VALUE_STEP + caseNumber) % K_LRU_VALUE_MODULUS) + K_LRU_VALUE_BASE;
    }
    return spec;
}

const char* LruOpLabel(LruOp op)
{
    if (op == LruOp::LOOKUP_VALUE) {
        return K_LRU_OP_LABEL_LOOKUP;
    }
    if (op == LruOp::EVICTION_COUNT) {
        return K_LRU_OP_LABEL_EVICTION;
    }
    return K_LRU_OP_LABEL_HIT;
}

const char* LruOpDescription(LruOp op)
{
    if (op == LruOp::LOOKUP_VALUE) {
        return K_LRU_OP_DESC_LOOKUP;
    }
    if (op == LruOp::EVICTION_COUNT) {
        return K_LRU_OP_DESC_EVICTION;
    }
    return K_LRU_OP_DESC_HIT;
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

// === Helpers: Ordered-Array Cache ===

int32_t FindEntry(const int32_t keys[], size_t size, int32_t key)
{
    for (size_t i = 0; i < size; i++) {
        if (keys[i] == key) {
            return static_cast<int32_t>(i);
        }
    }
    return K_INT_MINUS_ONE;
}

void MoveToFront(LruCache& cache, size_t index)
{
    const int32_t key = cache.keys[index];
    const int32_t value = cache.values[index];
    for (size_t i = index; i > 0; i--) {
        cache.keys[i] = cache.keys[i - 1];
        cache.values[i] = cache.values[i - 1];
    }
    cache.keys[0] = key;
    cache.values[0] = value;
}

void CachePut(LruCache& cache, int32_t key, int32_t value)
{
    const int32_t index = FindEntry(cache.keys, cache.size, key);
    if (index >= K_INT_ZERO) {
        const size_t sizeBefore = cache.size;
        cache.values[static_cast<size_t>(index)] = value;
        MoveToFront(cache, static_cast<size_t>(index));
        cache.updateCount++;
        if (cache.size != sizeBefore) {
            cache.updateSizeViolations++;
        }
        return;
    }
    if (cache.size == cache.capacity) {
        const size_t slot = static_cast<size_t>(cache.evictionCount);
        if (slot < K_LRU_MAX_OPS) {
            cache.evictedKeys[slot] = cache.keys[cache.size - 1];
        }
        cache.evictionCount++;
        cache.size--;
    }
    cache.keys[cache.size] = key;
    cache.values[cache.size] = value;
    cache.size++;
    MoveToFront(cache, cache.size - 1);
}

int32_t CacheGet(LruCache& cache, int32_t key)
{
    const int32_t index = FindEntry(cache.keys, cache.size, key);
    if (index < K_INT_ZERO) {
        cache.missCount++;
        return K_LRU_ABSENT;
    }
    MoveToFront(cache, static_cast<size_t>(index));
    cache.hitCount++;
    return cache.values[0];
}

int32_t CacheLookupValue(const LruCache& cache, int32_t key)
{
    const int32_t index = FindEntry(cache.keys, cache.size, key);
    return (index < K_INT_ZERO) ? K_LRU_ABSENT : cache.values[static_cast<size_t>(index)];
}

void RunLruOps(const LruCaseSpec& spec, LruCache& cache)
{
    for (size_t i = 0; i < K_LRU_MAX_OPS; i++) {
        if (spec.kinds[i] == K_LRU_KIND_PUT) {
            CachePut(cache, spec.keys[i], spec.values[i]);
        } else {
            CacheGet(cache, spec.keys[i]);
        }
        if (cache.size > cache.capacity) {
            cache.capacityViolations++;
        }
    }
}

// === Helpers: Last-Use Reference Model ===

void ReferencePut(LruReference& ref, int32_t key, int32_t value, size_t time)
{
    const size_t slot = static_cast<size_t>(key);
    if (ref.present[slot]) {
        ref.values[slot] = value;
        ref.lastUse[slot] = time;
        ref.updateCount++;
        return;
    }
    if (ref.count == ref.capacity) {
        size_t oldest = 0;
        bool found = false;
        for (size_t k = 0; k < K_LRU_KEY_MODULUS; k++) {
            if (ref.present[k] && (!found || ref.lastUse[k] < ref.lastUse[oldest])) {
                oldest = k;
                found = true;
            }
        }
        ref.present[oldest] = false;
        ref.count--;
        ref.evictionCount++;
    }
    ref.present[slot] = true;
    ref.values[slot] = value;
    ref.lastUse[slot] = time;
    ref.count++;
}

int32_t ReferenceLookupValue(const LruReference& ref, int32_t key)
{
    const size_t slot = static_cast<size_t>(key);
    if (slot >= K_LRU_KEY_MODULUS || !ref.present[slot]) {
        return K_LRU_ABSENT;
    }
    return ref.values[slot];
}

void RunReferenceOps(const LruCaseSpec& spec, LruReference& ref)
{
    for (size_t i = 0; i < K_LRU_MAX_OPS; i++) {
        const size_t slot = static_cast<size_t>(spec.keys[i]);
        if (spec.kinds[i] == K_LRU_KIND_PUT) {
            ReferencePut(ref, spec.keys[i], spec.values[i], i);
        } else if (ref.present[slot]) {
            ref.lastUse[slot] = i;
            ref.hitCount++;
        } else {
            ref.missCount++;
        }
    }
}

// === Helpers: Cross-Model Comparison ===

bool CompareRecencyOrder(const LruCache& cache, const LruReference& ref)
{
    bool consumed[K_LRU_KEY_MODULUS] = {};
    for (size_t p = 0; p < cache.size; p++) {
        size_t best = 0;
        bool found = false;
        for (size_t k = 0; k < K_LRU_KEY_MODULUS; k++) {
            if (ref.present[k] && !consumed[k] && (!found || ref.lastUse[k] > ref.lastUse[best])) {
                best = k;
                found = true;
            }
        }
        if (!found || cache.keys[p] != static_cast<int32_t>(best)) {
            return false;
        }
        consumed[best] = true;
    }
    return true;
}

// === Helpers: Derived Metrics ===

void ComputeLruMetrics(const LruCaseSpec& spec, const LruCache& cache, const LruReference& ref,
    LruOutcome& outcome)
{
    LruDerived& derived = outcome.derived;
    derived.hitCount = cache.hitCount;
    derived.missCount = cache.missCount;
    derived.evictionCount = cache.evictionCount;
    derived.updateCount = cache.updateCount;
    derived.finalSize = static_cast<int32_t>(cache.size);
    derived.lookupValue = CacheLookupValue(cache, spec.queryKey);
    derived.neverInsertedKey = static_cast<int32_t>(K_LRU_KEY_MODULUS + spec.caseNumber);
    derived.orderMatchesReference = CompareRecencyOrder(cache, ref);
    derived.contentsMaxError = K_INT_ZERO;
    for (size_t k = 0; k < K_LRU_KEY_MODULUS; k++) {
        const int32_t key = static_cast<int32_t>(k);
        const int32_t left = CacheLookupValue(cache, key);
        const int32_t right = ReferenceLookupValue(ref, key);
        const int32_t diff = (left > right) ? left - right : right - left;
        if (diff > derived.contentsMaxError) {
            derived.contentsMaxError = diff;
        }
    }
    derived.evictedAbsentKey = K_LRU_ABSENT;
    const size_t recorded = static_cast<size_t>(cache.evictionCount);
    for (size_t i = 0; i < recorded && i < K_LRU_MAX_OPS; i++) {
        const int32_t key = cache.evictedKeys[i];
        if (CacheLookupValue(cache, key) == K_LRU_ABSENT) {
            derived.evictedAbsentKey = key;
            break;
        }
    }
}

void FinalizeLruChecks(const LruCaseSpec& spec, const LruCache& cache, const LruReference& ref,
    LruDerived& derived)
{
    derived.contentsMatchReference = derived.contentsMaxError == K_INT_ZERO;
    derived.countsMatchReference = cache.hitCount == ref.hitCount && cache.missCount == ref.missCount &&
        cache.evictionCount == ref.evictionCount && cache.updateCount == ref.updateCount &&
        cache.size == ref.count;
    derived.capacityRespected = cache.capacityViolations == K_INT_ZERO;
    derived.updatesPreserveSize = cache.updateSizeViolations == K_INT_ZERO;
    derived.evictedKeyAbsent = derived.evictedAbsentKey != K_LRU_ABSENT;
    derived.neverInsertedAbsent = CacheLookupValue(cache, derived.neverInsertedKey) == K_LRU_ABSENT;
    derived.lookupMatchesReference = derived.lookupValue == ReferenceLookupValue(ref, spec.queryKey);
    derived.isSane = derived.contentsMatchReference && derived.orderMatchesReference &&
        derived.countsMatchReference && derived.capacityRespected && derived.updatesPreserveSize &&
        derived.evictedKeyAbsent && derived.neverInsertedAbsent && derived.lookupMatchesReference;
}

int32_t ResolveLruResult(LruOp op, const LruDerived& derived)
{
    if (op == LruOp::LOOKUP_VALUE) {
        return derived.lookupValue;
    }
    if (op == LruOp::EVICTION_COUNT) {
        return derived.evictionCount;
    }
    return derived.hitCount;
}

LruOutcome SolveLru(const LruCaseSpec& spec)
{
    LruCache cache = {};
    LruReference ref = {};
    cache.capacity = spec.capacity;
    ref.capacity = spec.capacity;
    RunLruOps(spec, cache);
    RunReferenceOps(spec, ref);
    LruOutcome outcome;
    for (size_t i = 0; i < K_LRU_MAX_CAPACITY; i++) {
        outcome.finalKeys[i] = cache.keys[i];
        outcome.finalValues[i] = cache.values[i];
    }
    ComputeLruMetrics(spec, cache, ref, outcome);
    FinalizeLruChecks(spec, cache, ref, outcome.derived);
    outcome.result = ResolveLruResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetLruHeaderProperties(napi_env env, napi_value result, const LruCaseSpec& spec, const LruOutcome& outcome)
{
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_LRU_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_LRU_DOMAIN_LABEL);
    SetNamedString(env, result, "op", LruOpLabel(spec.op));
    SetNamedString(env, result, "description", LruOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "capacity", static_cast<int32_t>(spec.capacity));
    SetNamedInt32(env, result, "queryKey", spec.queryKey);
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.capacity <= K_LRU_CATEGORY_SMALL_MAX)
        ? K_LRU_CATEGORY_LABEL_SMALL : K_LRU_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_LRU_DIFFICULTY_LABEL);
}

void SetLruMetricProperties(napi_env env, napi_value result, const LruDerived& derived)
{
    SetNamedInt32(env, result, "hitCount", derived.hitCount);
    SetNamedInt32(env, result, "missCount", derived.missCount);
    SetNamedInt32(env, result, "evictionCount", derived.evictionCount);
    SetNamedInt32(env, result, "updateCount", derived.updateCount);
    SetNamedInt32(env, result, "finalSize", derived.finalSize);
    SetNamedInt32(env, result, "lookupValue", derived.lookupValue);
    SetNamedInt32(env, result, "contentsMaxError", derived.contentsMaxError);
    SetNamedInt32(env, result, "evictedAbsentKey", derived.evictedAbsentKey);
    SetNamedInt32(env, result, "neverInsertedKey", derived.neverInsertedKey);
}

void SetLruCheckProperties(napi_env env, napi_value result, const LruDerived& derived)
{
    SetNamedBool(env, result, "contentsMatchReference", derived.contentsMatchReference);
    SetNamedBool(env, result, "orderMatchesReference", derived.orderMatchesReference);
    SetNamedBool(env, result, "countsMatchReference", derived.countsMatchReference);
    SetNamedBool(env, result, "capacityRespected", derived.capacityRespected);
    SetNamedBool(env, result, "updatesPreserveSize", derived.updatesPreserveSize);
    SetNamedBool(env, result, "evictedKeyAbsent", derived.evictedKeyAbsent);
    SetNamedBool(env, result, "neverInsertedAbsent", derived.neverInsertedAbsent);
    SetNamedBool(env, result, "lookupMatchesReference", derived.lookupMatchesReference);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

bool SetLruArrayProperty(napi_env env, napi_value result, const char* name, const int32_t values[], size_t size)
{
    napi_value array = BuildIntArray(env, values, size);
    if (array == nullptr) {
        return false;
    }
    return napi_set_named_property(env, result, name, array) == napi_ok;
}

bool SetLruArrayProperties(napi_env env, napi_value result, const LruCaseSpec& spec, const LruOutcome& outcome)
{
    if (!SetLruArrayProperty(env, result, "kinds", spec.kinds, K_LRU_MAX_OPS)) {
        return false;
    }
    if (!SetLruArrayProperty(env, result, "keys", spec.keys, K_LRU_MAX_OPS)) {
        return false;
    }
    if (!SetLruArrayProperty(env, result, "values", spec.values, K_LRU_MAX_OPS)) {
        return false;
    }
    if (!SetLruArrayProperty(env, result, "finalKeys", outcome.finalKeys, K_LRU_MAX_CAPACITY)) {
        return false;
    }
    return SetLruArrayProperty(env, result, "finalValues", outcome.finalValues, K_LRU_MAX_CAPACITY);
}

napi_value BuildLruResult(napi_env env, const LruCaseSpec& spec, const LruOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetLruHeaderProperties(env, result, spec, outcome);
    SetLruMetricProperties(env, result, outcome.derived);
    SetLruCheckProperties(env, result, outcome.derived);
    SetLruArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunLruCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_LRU_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid lru case");
        return nullptr;
    }
    const auto spec = GetLruCaseSpec(caseIndex);
    const LruOutcome outcome = SolveLru(spec);
    return BuildLruResult(env, spec, outcome);
}

}  // namespace

static napi_value InitLruSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_LRU_CASE_COUNT);
    exportNames.reserve(K_LRU_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_LRU_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testLruCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunLruCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_lruSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitLruSuite,
    .nm_modname = "lru_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterLruSuiteModule(void)
{
    napi_module_register(&g_lruSuiteModule);
}
