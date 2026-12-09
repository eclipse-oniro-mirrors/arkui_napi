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

// This suite exercises disjoint set union with path compression and union by
// size. Every case replays a deterministic union sequence and cross-checks
// all-pairs connectivity and the component count against an independent BFS
// over an adjacency matrix built from the same sequence. Two reserved elements
// are never unioned, so they must always stay disconnected (negative path).

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_UF_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Element Count Cycle ---
constexpr size_t K_UF_SIZE_CYCLE = 3;
constexpr size_t K_UF_SIZE_SMALL = 8;
constexpr size_t K_UF_SIZE_MEDIUM = 12;
constexpr size_t K_UF_SIZE_LARGE = 16;
constexpr size_t K_UF_SIZE_INDEX_SMALL = 0;
constexpr size_t K_UF_SIZE_INDEX_MEDIUM = 1;
constexpr size_t K_UF_MAX_N = 16;
constexpr size_t K_UF_RESERVED_ELEMENTS = 2;
constexpr size_t K_UF_LAST_OFFSET = 1;

// --- Union Sequence ---
constexpr size_t K_UF_MAX_UNIONS = 20;
constexpr size_t K_UF_UNION_BASE = 10;
constexpr size_t K_UF_UNION_SPAN = 9;
constexpr size_t K_UF_LEFT_STEP = 3;
constexpr size_t K_UF_RIGHT_STEP = 5;
constexpr size_t K_UF_RIGHT_OFFSET = 1;
constexpr size_t K_UF_LEFT_CASE_MIX = 7;
constexpr size_t K_UF_RIGHT_CASE_MIX = 11;

// --- Query Selection ---
constexpr size_t K_UF_QUERY_MIX = 5;
constexpr size_t K_UF_QUERY_PAIR_OFFSET = 3;

// --- Op Cycle ---
constexpr size_t K_UF_OP_CYCLE = 3;
constexpr size_t K_UF_OP_INDEX_FIND_ROOT = 0;
constexpr size_t K_UF_OP_INDEX_COMPONENT_COUNT = 1;
constexpr size_t K_UF_OP_INDEX_CONNECTED = 2;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;

// --- Size Category & Difficulty ---
constexpr size_t K_UF_CATEGORY_SMALL_MAX = 8;
const char* const K_UF_CATEGORY_LABEL_SMALL = "small";
const char* const K_UF_CATEGORY_LABEL_LARGE = "large";
const char* const K_UF_DIFFICULTY_LABEL = "near_constant_amortized";

// --- Op Labels ---
const char* const K_UF_OP_LABEL_FIND_ROOT = "FIND_ROOT";
const char* const K_UF_OP_LABEL_COMPONENT_COUNT = "COMPONENT_COUNT";
const char* const K_UF_OP_LABEL_CONNECTED = "CONNECTED";

// --- Op Descriptions ---
const char* const K_UF_OP_DESC_FIND_ROOT = "representative of the query element after all unions";
const char* const K_UF_OP_DESC_COMPONENT_COUNT = "number of disjoint components after all unions";
const char* const K_UF_OP_DESC_CONNECTED = "whether the query pair shares a component";

// --- Domain & Category Labels ---
const char* const K_UF_DOMAIN_LABEL = "disjoint_set";
const char* const K_UF_CATEGORY_LABEL = "union_find";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class UnionFindOp {
    FIND_ROOT,
    COMPONENT_COUNT,
    CONNECTED,
};

struct UnionFindCaseSpec {
    std::string name;
    UnionFindOp op;
    size_t caseNumber;
    size_t elementCount;
    size_t unionCount;
    size_t queryA;
    size_t queryB;
    int32_t left[K_UF_MAX_UNIONS];
    int32_t right[K_UF_MAX_UNIONS];
};

struct UnionFindState {
    int32_t parent[K_UF_MAX_N];
    int32_t componentSize[K_UF_MAX_N];
    int32_t componentCount;
    int32_t redundantUnions;
    bool redundantUnionStable;
};

struct UnionFindDerived {
    int32_t componentCount;
    int32_t redundantUnions;
    int32_t queryRoot;
    int32_t queryConnected;
    int32_t referenceComponentCount;
    int32_t connectivityErrors;
    int32_t stabilityViolations;
    int32_t sizeSum;
    int32_t sizeMismatches;
    int32_t largestComponent;
    bool connectivityMatchesReference;
    bool componentCountMatches;
    bool findStable;
    bool sizeBookkeepingHolds;
    bool componentSizesMatch;
    bool redundantUnionStable;
    bool isolatedPairDisconnected;
    bool isSane;
};

struct UnionFindOutcome {
    int32_t result;
    int32_t parents[K_UF_MAX_N];
    int32_t roots[K_UF_MAX_N];
    int32_t sizes[K_UF_MAX_N];
    UnionFindDerived derived;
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

size_t ResolveUnionFindSize(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_UF_SIZE_CYCLE;
    if (cycle == K_UF_SIZE_INDEX_SMALL) {
        return K_UF_SIZE_SMALL;
    }
    if (cycle == K_UF_SIZE_INDEX_MEDIUM) {
        return K_UF_SIZE_MEDIUM;
    }
    return K_UF_SIZE_LARGE;
}

UnionFindOp ResolveUnionFindOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_UF_OP_CYCLE;
    if (cycle == K_UF_OP_INDEX_FIND_ROOT) {
        return UnionFindOp::FIND_ROOT;
    }
    if (cycle == K_UF_OP_INDEX_COMPONENT_COUNT) {
        return UnionFindOp::COMPONENT_COUNT;
    }
    return UnionFindOp::CONNECTED;
}

UnionFindCaseSpec GetUnionFindCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    UnionFindCaseSpec spec;
    spec.name = BuildIndexedName("unionFindCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.elementCount = ResolveUnionFindSize(caseNumber);
    spec.unionCount = K_UF_UNION_BASE + caseNumber % K_UF_UNION_SPAN;
    spec.queryA = (caseNumber * K_UF_QUERY_MIX) % spec.elementCount;
    spec.queryB = (spec.queryA + K_UF_QUERY_PAIR_OFFSET + caseNumber) % spec.elementCount;
    spec.op = ResolveUnionFindOp(caseNumber);
    const size_t span = spec.elementCount - K_UF_RESERVED_ELEMENTS;
    for (size_t i = 0; i < K_UF_MAX_UNIONS; i++) {
        spec.left[i] = K_INT_ZERO;
        spec.right[i] = K_INT_ZERO;
    }
    for (size_t i = 0; i < spec.unionCount; i++) {
        spec.left[i] = static_cast<int32_t>((i * K_UF_LEFT_STEP + caseNumber * K_UF_LEFT_CASE_MIX) % span);
        spec.right[i] =
            static_cast<int32_t>((i * K_UF_RIGHT_STEP + caseNumber * K_UF_RIGHT_CASE_MIX + K_UF_RIGHT_OFFSET) % span);
    }
    return spec;
}

const char* UnionFindOpLabel(UnionFindOp op)
{
    if (op == UnionFindOp::FIND_ROOT) {
        return K_UF_OP_LABEL_FIND_ROOT;
    }
    if (op == UnionFindOp::COMPONENT_COUNT) {
        return K_UF_OP_LABEL_COMPONENT_COUNT;
    }
    return K_UF_OP_LABEL_CONNECTED;
}

const char* UnionFindOpDescription(UnionFindOp op)
{
    if (op == UnionFindOp::FIND_ROOT) {
        return K_UF_OP_DESC_FIND_ROOT;
    }
    if (op == UnionFindOp::COMPONENT_COUNT) {
        return K_UF_OP_DESC_COMPONENT_COUNT;
    }
    return K_UF_OP_DESC_CONNECTED;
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

// === Helpers: Disjoint Set Union ===

int32_t FindRoot(int32_t parent[], int32_t element)
{
    int32_t root = element;
    while (parent[root] != root) {
        root = parent[root];
    }
    int32_t cursor = element;
    while (parent[cursor] != root) {
        const int32_t next = parent[cursor];
        parent[cursor] = root;
        cursor = next;
    }
    return root;
}

bool UnionElements(UnionFindState& state, int32_t left, int32_t right)
{
    int32_t leftRoot = FindRoot(state.parent, left);
    int32_t rightRoot = FindRoot(state.parent, right);
    if (leftRoot == rightRoot) {
        return false;
    }
    if (state.componentSize[leftRoot] < state.componentSize[rightRoot]) {
        const int32_t swap = leftRoot;
        leftRoot = rightRoot;
        rightRoot = swap;
    }
    state.parent[rightRoot] = leftRoot;
    state.componentSize[leftRoot] += state.componentSize[rightRoot];
    state.componentCount -= K_INT_ONE;
    return true;
}

void ApplyUnions(const UnionFindCaseSpec& spec, UnionFindState& state)
{
    for (size_t i = 0; i < K_UF_MAX_N; i++) {
        state.parent[i] = static_cast<int32_t>(i);
        state.componentSize[i] = K_INT_ONE;
    }
    state.componentCount = static_cast<int32_t>(spec.elementCount);
    state.redundantUnions = K_INT_ZERO;
    state.redundantUnionStable = true;
    for (size_t i = 0; i < spec.unionCount; i++) {
        const int32_t before = state.componentCount;
        if (!UnionElements(state, spec.left[i], spec.right[i])) {
            state.redundantUnions++;
            if (state.componentCount != before) {
                state.redundantUnionStable = false;
            }
        }
    }
}

// === Helpers: Naive Reference ===

void BuildAdjacency(const UnionFindCaseSpec& spec, bool adjacency[][K_UF_MAX_N])
{
    for (size_t i = 0; i < K_UF_MAX_N; i++) {
        for (size_t j = 0; j < K_UF_MAX_N; j++) {
            adjacency[i][j] = false;
        }
    }
    for (size_t i = 0; i < spec.unionCount; i++) {
        const size_t a = static_cast<size_t>(spec.left[i]);
        const size_t b = static_cast<size_t>(spec.right[i]);
        adjacency[a][b] = true;
        adjacency[b][a] = true;
    }
}

bool ReferenceConnected(const bool adjacency[][K_UF_MAX_N], size_t n, size_t source, size_t target)
{
    bool seen[K_UF_MAX_N];
    size_t queue[K_UF_MAX_N];
    for (size_t i = 0; i < K_UF_MAX_N; i++) {
        seen[i] = false;
    }
    size_t head = 0;
    size_t tail = 0;
    queue[tail] = source;
    tail++;
    seen[source] = true;
    while (head < tail) {
        const size_t cur = queue[head];
        head++;
        for (size_t next = 0; next < n; next++) {
            if (adjacency[cur][next] && !seen[next]) {
                seen[next] = true;
                queue[tail] = next;
                tail++;
            }
        }
    }
    return seen[target];
}

int32_t ReferenceComponentCount(const bool adjacency[][K_UF_MAX_N], size_t n)
{
    int32_t count = K_INT_ZERO;
    for (size_t i = 0; i < n; i++) {
        bool firstInComponent = true;
        for (size_t j = 0; j < i; j++) {
            if (ReferenceConnected(adjacency, n, i, j)) {
                firstInComponent = false;
                break;
            }
        }
        if (firstInComponent) {
            count++;
        }
    }
    return count;
}

// === Helpers: Derived Metrics ===

void ComputeUnionFindConnectivity(const UnionFindCaseSpec& spec, UnionFindState& state, UnionFindDerived& derived)
{
    bool adjacency[K_UF_MAX_N][K_UF_MAX_N];
    BuildAdjacency(spec, adjacency);
    derived.connectivityErrors = K_INT_ZERO;
    for (size_t i = 0; i < spec.elementCount; i++) {
        for (size_t j = 0; j < spec.elementCount; j++) {
            const bool dsuConnected =
                FindRoot(state.parent, static_cast<int32_t>(i)) == FindRoot(state.parent, static_cast<int32_t>(j));
            if (dsuConnected != ReferenceConnected(adjacency, spec.elementCount, i, j)) {
                derived.connectivityErrors++;
            }
        }
    }
    derived.referenceComponentCount = ReferenceComponentCount(adjacency, spec.elementCount);
    const size_t isolatedA = spec.elementCount - K_UF_RESERVED_ELEMENTS;
    const size_t isolatedB = spec.elementCount - K_UF_LAST_OFFSET;
    const int32_t rootA = FindRoot(state.parent, static_cast<int32_t>(isolatedA));
    const int32_t rootB = FindRoot(state.parent, static_cast<int32_t>(isolatedB));
    derived.isolatedPairDisconnected = rootA != rootB &&
        !ReferenceConnected(adjacency, spec.elementCount, isolatedA, isolatedB);
}

void ComputeUnionFindStability(const UnionFindCaseSpec& spec, UnionFindState& state, UnionFindOutcome& outcome)
{
    outcome.derived.stabilityViolations = K_INT_ZERO;
    for (size_t i = 0; i < spec.elementCount; i++) {
        const int32_t root = FindRoot(state.parent, static_cast<int32_t>(i));
        outcome.roots[i] = root;
        if (FindRoot(state.parent, root) != root || state.parent[i] != root) {
            outcome.derived.stabilityViolations++;
        }
    }
}

void ComputeUnionFindSizes(const UnionFindCaseSpec& spec, UnionFindState& state, UnionFindOutcome& outcome)
{
    UnionFindDerived& derived = outcome.derived;
    derived.sizeSum = K_INT_ZERO;
    derived.sizeMismatches = K_INT_ZERO;
    derived.largestComponent = K_INT_ZERO;
    int32_t census[K_UF_MAX_N];
    for (size_t i = 0; i < K_UF_MAX_N; i++) {
        census[i] = K_INT_ZERO;
        outcome.parents[i] = state.parent[i];
        outcome.sizes[i] = state.componentSize[i];
    }
    for (size_t i = 0; i < spec.elementCount; i++) {
        census[outcome.roots[i]]++;
    }
    for (size_t i = 0; i < spec.elementCount; i++) {
        if (state.parent[i] == static_cast<int32_t>(i)) {
            derived.sizeSum += state.componentSize[i];
            if (state.componentSize[i] > derived.largestComponent) {
                derived.largestComponent = state.componentSize[i];
            }
            if (state.componentSize[i] != census[i]) {
                derived.sizeMismatches++;
            }
        }
    }
}

void ComputeUnionFindQuery(const UnionFindCaseSpec& spec, UnionFindState& state, UnionFindDerived& derived)
{
    derived.queryRoot = FindRoot(state.parent, static_cast<int32_t>(spec.queryA));
    const int32_t otherRoot = FindRoot(state.parent, static_cast<int32_t>(spec.queryB));
    derived.queryConnected = (derived.queryRoot == otherRoot) ? K_INT_ONE : K_INT_ZERO;
}

void FinalizeUnionFindChecks(const UnionFindCaseSpec& spec, const UnionFindState& state, UnionFindDerived& derived)
{
    derived.componentCount = state.componentCount;
    derived.redundantUnions = state.redundantUnions;
    derived.connectivityMatchesReference = derived.connectivityErrors == K_INT_ZERO;
    derived.componentCountMatches = derived.componentCount == derived.referenceComponentCount;
    derived.findStable = derived.stabilityViolations == K_INT_ZERO;
    derived.sizeBookkeepingHolds = derived.sizeSum == static_cast<int32_t>(spec.elementCount);
    derived.componentSizesMatch = derived.sizeMismatches == K_INT_ZERO;
    derived.redundantUnionStable = state.redundantUnionStable;
    derived.isSane = derived.connectivityMatchesReference && derived.componentCountMatches && derived.findStable &&
        derived.sizeBookkeepingHolds && derived.componentSizesMatch && derived.redundantUnionStable &&
        derived.isolatedPairDisconnected;
}

int32_t ResolveUnionFindResult(UnionFindOp op, const UnionFindDerived& derived)
{
    if (op == UnionFindOp::FIND_ROOT) {
        return derived.queryRoot;
    }
    if (op == UnionFindOp::COMPONENT_COUNT) {
        return derived.componentCount;
    }
    return derived.queryConnected;
}

UnionFindOutcome SolveUnionFind(const UnionFindCaseSpec& spec)
{
    UnionFindOutcome outcome;
    UnionFindState state;
    ApplyUnions(spec, state);
    ComputeUnionFindStability(spec, state, outcome);
    ComputeUnionFindConnectivity(spec, state, outcome.derived);
    ComputeUnionFindSizes(spec, state, outcome);
    ComputeUnionFindQuery(spec, state, outcome.derived);
    FinalizeUnionFindChecks(spec, state, outcome.derived);
    outcome.result = ResolveUnionFindResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetUnionFindMetricProperties(napi_env env, napi_value result, const UnionFindDerived& derived)
{
    SetNamedInt32(env, result, "componentCount", derived.componentCount);
    SetNamedInt32(env, result, "queryRoot", derived.queryRoot);
    SetNamedInt32(env, result, "queryConnected", derived.queryConnected);
    SetNamedInt32(env, result, "referenceComponentCount", derived.referenceComponentCount);
    SetNamedInt32(env, result, "connectivityErrors", derived.connectivityErrors);
    SetNamedInt32(env, result, "stabilityViolations", derived.stabilityViolations);
    SetNamedInt32(env, result, "redundantUnions", derived.redundantUnions);
    SetNamedInt32(env, result, "sizeSum", derived.sizeSum);
    SetNamedInt32(env, result, "sizeMismatches", derived.sizeMismatches);
    SetNamedInt32(env, result, "largestComponent", derived.largestComponent);
}

void SetUnionFindCheckProperties(napi_env env, napi_value result, const UnionFindDerived& derived)
{
    SetNamedBool(env, result, "connectivityMatchesReference", derived.connectivityMatchesReference);
    SetNamedBool(env, result, "componentCountMatches", derived.componentCountMatches);
    SetNamedBool(env, result, "findStable", derived.findStable);
    SetNamedBool(env, result, "sizeBookkeepingHolds", derived.sizeBookkeepingHolds);
    SetNamedBool(env, result, "componentSizesMatch", derived.componentSizesMatch);
    SetNamedBool(env, result, "redundantUnionStable", derived.redundantUnionStable);
    SetNamedBool(env, result, "isolatedPairDisconnected", derived.isolatedPairDisconnected);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

void SetUnionFindHeaderProperties(napi_env env, napi_value result, const UnionFindCaseSpec& spec,
    const UnionFindOutcome& outcome)
{
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_UF_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_UF_DOMAIN_LABEL);
    SetNamedString(env, result, "op", UnionFindOpLabel(spec.op));
    SetNamedString(env, result, "description", UnionFindOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "elementCount", static_cast<int32_t>(spec.elementCount));
    SetNamedInt32(env, result, "unionCount", static_cast<int32_t>(spec.unionCount));
    SetNamedInt32(env, result, "queryA", static_cast<int32_t>(spec.queryA));
    SetNamedInt32(env, result, "queryB", static_cast<int32_t>(spec.queryB));
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.elementCount <= K_UF_CATEGORY_SMALL_MAX)
        ? K_UF_CATEGORY_LABEL_SMALL : K_UF_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_UF_DIFFICULTY_LABEL);
}

bool SetUnionFindArrayProperty(napi_env env, napi_value result, const char* name, const int32_t values[], size_t size)
{
    napi_value array = BuildIntArray(env, values, size);
    if (array == nullptr) {
        return false;
    }
    return napi_set_named_property(env, result, name, array) == napi_ok;
}

bool SetUnionFindArrayProperties(napi_env env, napi_value result, const UnionFindCaseSpec& spec,
    const UnionFindOutcome& outcome)
{
    if (!SetUnionFindArrayProperty(env, result, "parents", outcome.parents, spec.elementCount)) {
        return false;
    }
    if (!SetUnionFindArrayProperty(env, result, "roots", outcome.roots, spec.elementCount)) {
        return false;
    }
    if (!SetUnionFindArrayProperty(env, result, "sizes", outcome.sizes, spec.elementCount)) {
        return false;
    }
    if (!SetUnionFindArrayProperty(env, result, "unionLeft", spec.left, spec.unionCount)) {
        return false;
    }
    return SetUnionFindArrayProperty(env, result, "unionRight", spec.right, spec.unionCount);
}

napi_value BuildUnionFindResult(napi_env env, const UnionFindCaseSpec& spec, const UnionFindOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetUnionFindHeaderProperties(env, result, spec, outcome);
    SetUnionFindMetricProperties(env, result, outcome.derived);
    SetUnionFindCheckProperties(env, result, outcome.derived);
    SetUnionFindArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunUnionFindCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_UF_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid union find case");
        return nullptr;
    }
    const auto spec = GetUnionFindCaseSpec(caseIndex);
    const UnionFindOutcome outcome = SolveUnionFind(spec);
    return BuildUnionFindResult(env, spec, outcome);
}

}  // namespace

static napi_value InitUnionFindSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_UF_CASE_COUNT);
    exportNames.reserve(K_UF_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_UF_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testUnionFindCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunUnionFindCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_unionFindSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitUnionFindSuite,
    .nm_modname = "union_find_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterUnionFindSuiteModule(void)
{
    napi_module_register(&g_unionFindSuiteModule);
}
