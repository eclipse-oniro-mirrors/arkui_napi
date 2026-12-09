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

// This suite exercises a prefix tree over a bounded lowercase alphabet with a
// fixed node pool. Every case cross-checks trie prefix counts and word presence
// against naive scans over the word list, verifies the node count against an
// independent distinct-prefix count, and confirms that re-inserting a known
// word is a no-op. Negative paths: an absent word must be reported absent and
// an out-of-alphabet word must be rejected by the inserter without mutation.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_TRIE_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Word Fixtures ---
constexpr size_t K_TRIE_ALPHABET_SIZE = 4;
constexpr size_t K_TRIE_MAX_WORD_LEN = 6;
constexpr size_t K_TRIE_WORD_CAPACITY = K_TRIE_MAX_WORD_LEN + 1;
constexpr size_t K_TRIE_WORD_COUNT_MIN = 12;
constexpr size_t K_TRIE_WORD_COUNT_SPAN = 9;
constexpr size_t K_TRIE_MAX_WORDS = K_TRIE_WORD_COUNT_MIN + K_TRIE_WORD_COUNT_SPAN - 1;
constexpr size_t K_TRIE_SUFFIX_LEN_MIN = 3;
constexpr size_t K_TRIE_SUFFIX_LEN_SPAN = 2;
constexpr size_t K_TRIE_COMMON_PREFIX_SPAN = 3;
constexpr size_t K_TRIE_WORD_STEP = 5;
constexpr size_t K_TRIE_CASE_MIX = 7;
constexpr size_t K_TRIE_ROOT_NODES = 1;
constexpr size_t K_TRIE_SINGLE_CHILD = 1;
constexpr size_t K_TRIE_MAX_NODES = K_TRIE_MAX_WORDS * K_TRIE_MAX_WORD_LEN + K_TRIE_ROOT_NODES;
constexpr int32_t K_TRIE_NO_CHILD = 0;
constexpr int32_t K_TRIE_WALK_MISSING = -1;
constexpr char K_TRIE_BASE_CHAR = 'a';
constexpr char K_TRIE_ABSENT_CHAR = static_cast<char>(K_TRIE_BASE_CHAR + K_TRIE_ALPHABET_SIZE);

// --- Query Fixtures ---
constexpr size_t K_TRIE_QUERY_LEN_MIN = 2;
constexpr size_t K_TRIE_QUERY_LEN_SPAN = 5;
constexpr size_t K_TRIE_QUERY_MISS_CYCLE = 5;
constexpr size_t K_TRIE_ABSENT_WORD_LEN = 3;

// --- Op Cycle ---
constexpr size_t K_TRIE_OP_CYCLE = 3;
constexpr size_t K_TRIE_OP_INDEX_PREFIX_COUNT = 0;
constexpr size_t K_TRIE_OP_INDEX_LCP = 1;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;

// --- Word Count Category ---
constexpr size_t K_TRIE_CATEGORY_SMALL_MAX = 14;
const char* const K_TRIE_CATEGORY_LABEL_SMALL = "small";
const char* const K_TRIE_CATEGORY_LABEL_LARGE = "large";
const char* const K_TRIE_DIFFICULTY_LABEL = "linear_in_chars";

// --- Op Labels ---
const char* const K_TRIE_OP_LABEL_PREFIX_COUNT = "PREFIX_COUNT";
const char* const K_TRIE_OP_LABEL_LCP = "LONGEST_COMMON_PREFIX";
const char* const K_TRIE_OP_LABEL_WORD_PRESENT = "WORD_PRESENT";

// --- Op Descriptions ---
const char* const K_TRIE_OP_DESC_PREFIX_COUNT = "number of inserted words starting with the query prefix";
const char* const K_TRIE_OP_DESC_LCP = "length of the longest common prefix of all inserted words";
const char* const K_TRIE_OP_DESC_WORD_PRESENT = "whether the query word was inserted into the trie";

// --- Domain & Category Labels ---
const char* const K_TRIE_DOMAIN_LABEL = "prefix_tree";
const char* const K_TRIE_CATEGORY_LABEL = "trie";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class TrieOp {
    PREFIX_COUNT,
    LONGEST_COMMON_PREFIX,
    WORD_PRESENT,
};

struct TrieCaseSpec {
    std::string name;
    TrieOp op;
    size_t caseNumber;
    size_t wordCount;
    size_t queryLen;
    size_t wordLens[K_TRIE_MAX_WORDS];
    char words[K_TRIE_MAX_WORDS][K_TRIE_WORD_CAPACITY];
    char query[K_TRIE_WORD_CAPACITY];
};

struct TrieNode {
    int32_t children[K_TRIE_ALPHABET_SIZE];
    int32_t passCount;
    bool terminal;
};

struct Trie {
    TrieNode nodes[K_TRIE_MAX_NODES];
    size_t nodeCount;
    size_t depth;
};

struct TrieDerived {
    int32_t queryPrefixCount;
    int32_t naiveQueryPrefixCount;
    int32_t lcpLength;
    int32_t naiveLcpLength;
    int32_t wordPresent;
    int32_t naiveWordPresent;
    size_t nodeCount;
    size_t expectedNodeCount;
    size_t depth;
    bool insertionsSucceeded;
    bool prefixCountsMatchNaive;
    bool presenceMatchesNaive;
    bool queryPrefixCountMatches;
    bool wordPresentMatches;
    bool lcpMatchesNaive;
    bool nodeCountMatches;
    bool idempotentInsertHolds;
    bool absentWordRejected;
    bool invalidInsertRejected;
    bool isSane;
};

struct TrieOutcome {
    int32_t result;
    int32_t wordLengths[K_TRIE_MAX_WORDS];
    int32_t queryPrefixCounts[K_TRIE_WORD_CAPACITY];
    TrieDerived derived;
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

TrieOp ResolveTrieOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_TRIE_OP_CYCLE;
    if (cycle == K_TRIE_OP_INDEX_PREFIX_COUNT) {
        return TrieOp::PREFIX_COUNT;
    }
    if (cycle == K_TRIE_OP_INDEX_LCP) {
        return TrieOp::LONGEST_COMMON_PREFIX;
    }
    return TrieOp::WORD_PRESENT;
}

TrieCaseSpec GetTrieCaseSpec(size_t caseIndex)
{
    TrieCaseSpec spec;
    spec.caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    spec.name = BuildIndexedName("trieCase", spec.caseNumber);
    spec.op = ResolveTrieOp(spec.caseNumber);
    spec.wordCount = K_TRIE_WORD_COUNT_MIN + (spec.caseNumber % K_TRIE_WORD_COUNT_SPAN);
    const size_t prefixLen = (spec.caseNumber / K_TRIE_COMMON_PREFIX_SPAN) % K_TRIE_COMMON_PREFIX_SPAN;
    for (size_t i = 0; i < spec.wordCount; i++) {
        const size_t len = prefixLen + K_TRIE_SUFFIX_LEN_MIN + ((i + spec.caseNumber) % K_TRIE_SUFFIX_LEN_SPAN);
        spec.wordLens[i] = len;
        for (size_t j = 0; j < prefixLen; j++) {
            const size_t mixed = spec.caseNumber * K_TRIE_CASE_MIX + j;
            spec.words[i][j] = static_cast<char>(K_TRIE_BASE_CHAR + (mixed % K_TRIE_ALPHABET_SIZE));
        }
        size_t value = i * K_TRIE_WORD_STEP + spec.caseNumber * K_TRIE_CASE_MIX;
        for (size_t j = prefixLen; j < len; j++) {
            spec.words[i][j] = static_cast<char>(K_TRIE_BASE_CHAR + (value % K_TRIE_ALPHABET_SIZE));
            value /= K_TRIE_ALPHABET_SIZE;
        }
    }
    spec.queryLen = K_TRIE_QUERY_LEN_MIN + (spec.caseNumber % K_TRIE_QUERY_LEN_SPAN);
    const size_t sourceIndex = spec.caseNumber % spec.wordCount;
    if (spec.op == TrieOp::WORD_PRESENT && spec.caseNumber % K_TRIE_QUERY_MISS_CYCLE != 0) {
        spec.queryLen = spec.wordLens[sourceIndex];
    }
    for (size_t j = 0; j < spec.queryLen; j++) {
        spec.query[j] = (j < spec.wordLens[sourceIndex]) ? spec.words[sourceIndex][j] : K_TRIE_BASE_CHAR;
    }
    if (spec.caseNumber % K_TRIE_QUERY_MISS_CYCLE == 0) {
        spec.query[spec.queryLen - 1] = K_TRIE_ABSENT_CHAR;
    }
    return spec;
}

const char* TrieOpLabel(TrieOp op)
{
    if (op == TrieOp::PREFIX_COUNT) {
        return K_TRIE_OP_LABEL_PREFIX_COUNT;
    }
    if (op == TrieOp::LONGEST_COMMON_PREFIX) {
        return K_TRIE_OP_LABEL_LCP;
    }
    return K_TRIE_OP_LABEL_WORD_PRESENT;
}

const char* TrieOpDescription(TrieOp op)
{
    if (op == TrieOp::PREFIX_COUNT) {
        return K_TRIE_OP_DESC_PREFIX_COUNT;
    }
    if (op == TrieOp::LONGEST_COMMON_PREFIX) {
        return K_TRIE_OP_DESC_LCP;
    }
    return K_TRIE_OP_DESC_WORD_PRESENT;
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

// === Helpers: Trie Operations ===

int32_t TrieWalk(const Trie& trie, const char* word, size_t len)
{
    size_t node = 0;
    for (size_t j = 0; j < len; j++) {
        if (word[j] < K_TRIE_BASE_CHAR || word[j] >= K_TRIE_ABSENT_CHAR) {
            return K_TRIE_WALK_MISSING;
        }
        const size_t letter = static_cast<size_t>(word[j] - K_TRIE_BASE_CHAR);
        const int32_t child = trie.nodes[node].children[letter];
        if (child == K_TRIE_NO_CHILD) {
            return K_TRIE_WALK_MISSING;
        }
        node = static_cast<size_t>(child);
    }
    return static_cast<int32_t>(node);
}

bool TrieContains(const Trie& trie, const char* word, size_t len)
{
    const int32_t node = TrieWalk(trie, word, len);
    return node != K_TRIE_WALK_MISSING && trie.nodes[static_cast<size_t>(node)].terminal;
}

bool TrieInsert(Trie& trie, const char* word, size_t len)
{
    if (len == 0 || len > K_TRIE_MAX_WORD_LEN) {
        return false;
    }
    for (size_t j = 0; j < len; j++) {
        if (word[j] < K_TRIE_BASE_CHAR || word[j] >= K_TRIE_ABSENT_CHAR) {
            return false;
        }
    }
    if (TrieContains(trie, word, len)) {
        return true;
    }
    size_t node = 0;
    trie.nodes[node].passCount++;
    for (size_t j = 0; j < len; j++) {
        const size_t letter = static_cast<size_t>(word[j] - K_TRIE_BASE_CHAR);
        if (trie.nodes[node].children[letter] == K_TRIE_NO_CHILD) {
            if (trie.nodeCount >= K_TRIE_MAX_NODES) {
                return false;
            }
            trie.nodes[node].children[letter] = static_cast<int32_t>(trie.nodeCount);
            trie.nodeCount++;
        }
        node = static_cast<size_t>(trie.nodes[node].children[letter]);
        trie.nodes[node].passCount++;
    }
    trie.nodes[node].terminal = true;
    if (len > trie.depth) {
        trie.depth = len;
    }
    return true;
}

int32_t TriePrefixCount(const Trie& trie, const char* prefix, size_t len)
{
    const int32_t node = TrieWalk(trie, prefix, len);
    return (node == K_TRIE_WALK_MISSING) ? K_INT_ZERO : trie.nodes[static_cast<size_t>(node)].passCount;
}

size_t TrieLcpLength(const Trie& trie, size_t wordCount)
{
    size_t node = 0;
    size_t len = 0;
    while (len < K_TRIE_MAX_WORD_LEN && !trie.nodes[node].terminal &&
        trie.nodes[node].passCount == static_cast<int32_t>(wordCount)) {
        int32_t only = K_TRIE_NO_CHILD;
        size_t childCount = 0;
        for (size_t letter = 0; letter < K_TRIE_ALPHABET_SIZE; letter++) {
            if (trie.nodes[node].children[letter] != K_TRIE_NO_CHILD) {
                only = trie.nodes[node].children[letter];
                childCount++;
            }
        }
        if (childCount != K_TRIE_SINGLE_CHILD) {
            break;
        }
        node = static_cast<size_t>(only);
        len++;
    }
    return len;
}

// === Helpers: Naive Reference Scans ===

bool NaiveHasPrefix(const char* word, size_t len, const char* prefix, size_t prefixLen)
{
    if (prefixLen > len) {
        return false;
    }
    for (size_t j = 0; j < prefixLen; j++) {
        if (word[j] != prefix[j]) {
            return false;
        }
    }
    return true;
}

int32_t NaivePrefixCount(const TrieCaseSpec& spec, const char* prefix, size_t prefixLen)
{
    int32_t count = K_INT_ZERO;
    for (size_t i = 0; i < spec.wordCount; i++) {
        if (NaiveHasPrefix(spec.words[i], spec.wordLens[i], prefix, prefixLen)) {
            count++;
        }
    }
    return count;
}

bool NaiveContains(const TrieCaseSpec& spec, const char* word, size_t len)
{
    for (size_t i = 0; i < spec.wordCount; i++) {
        if (spec.wordLens[i] == len && NaiveHasPrefix(spec.words[i], len, word, len)) {
            return true;
        }
    }
    return false;
}

size_t NaiveLcpLength(const TrieCaseSpec& spec)
{
    for (size_t len = 0; len < spec.wordLens[0]; len++) {
        for (size_t i = 1; i < spec.wordCount; i++) {
            if (len >= spec.wordLens[i] || spec.words[i][len] != spec.words[0][len]) {
                return len;
            }
        }
    }
    return spec.wordLens[0];
}

bool NaivePrefixShared(const TrieCaseSpec& spec, size_t wordIndex, size_t plen)
{
    for (size_t k = 0; k < wordIndex; k++) {
        if (spec.wordLens[k] >= plen &&
            NaiveHasPrefix(spec.words[k], spec.wordLens[k], spec.words[wordIndex], plen)) {
            return true;
        }
    }
    return false;
}

size_t NaiveNodeCount(const TrieCaseSpec& spec)
{
    size_t count = K_TRIE_ROOT_NODES;
    for (size_t i = 0; i < spec.wordCount; i++) {
        for (size_t plen = 1; plen <= spec.wordLens[i]; plen++) {
            if (!NaivePrefixShared(spec, i, plen)) {
                count++;
            }
        }
    }
    return count;
}

// === Helpers: Derived Invariants ===

void ComputeTrieMetrics(const TrieCaseSpec& spec, Trie& trie, TrieOutcome& outcome)
{
    TrieDerived& derived = outcome.derived;
    derived.insertionsSucceeded = true;
    for (size_t i = 0; i < spec.wordCount; i++) {
        if (!TrieInsert(trie, spec.words[i], spec.wordLens[i])) {
            derived.insertionsSucceeded = false;
        }
        outcome.wordLengths[i] = static_cast<int32_t>(spec.wordLens[i]);
    }
    derived.nodeCount = trie.nodeCount;
    derived.depth = trie.depth;
    derived.queryPrefixCount = TriePrefixCount(trie, spec.query, spec.queryLen);
    derived.lcpLength = static_cast<int32_t>(TrieLcpLength(trie, spec.wordCount));
    derived.wordPresent = TrieContains(trie, spec.query, spec.queryLen) ? K_INT_ONE : K_INT_ZERO;
    const size_t beforeNodes = trie.nodeCount;
    TrieInsert(trie, spec.words[0], spec.wordLens[0]);
    derived.idempotentInsertHolds = trie.nodeCount == beforeNodes &&
        TriePrefixCount(trie, spec.query, spec.queryLen) == derived.queryPrefixCount;
    for (size_t plen = 0; plen <= spec.queryLen; plen++) {
        outcome.queryPrefixCounts[plen] = TriePrefixCount(trie, spec.query, plen);
    }
}

void ComputeTrieNaiveChecks(const TrieCaseSpec& spec, Trie& trie, TrieOutcome& outcome)
{
    TrieDerived& derived = outcome.derived;
    derived.naiveQueryPrefixCount = NaivePrefixCount(spec, spec.query, spec.queryLen);
    derived.naiveLcpLength = static_cast<int32_t>(NaiveLcpLength(spec));
    derived.naiveWordPresent = NaiveContains(spec, spec.query, spec.queryLen) ? K_INT_ONE : K_INT_ZERO;
    derived.expectedNodeCount = NaiveNodeCount(spec);
    derived.prefixCountsMatchNaive = true;
    derived.presenceMatchesNaive = true;
    for (size_t i = 0; i < spec.wordCount; i++) {
        for (size_t plen = 1; plen <= spec.wordLens[i]; plen++) {
            if (TriePrefixCount(trie, spec.words[i], plen) != NaivePrefixCount(spec, spec.words[i], plen)) {
                derived.prefixCountsMatchNaive = false;
            }
        }
        if (TrieContains(trie, spec.words[i], spec.wordLens[i]) !=
            NaiveContains(spec, spec.words[i], spec.wordLens[i])) {
            derived.presenceMatchesNaive = false;
        }
    }
    char absent[K_TRIE_WORD_CAPACITY];
    for (size_t j = 0; j < K_TRIE_ABSENT_WORD_LEN; j++) {
        absent[j] = K_TRIE_ABSENT_CHAR;
    }
    derived.absentWordRejected = !TrieContains(trie, absent, K_TRIE_ABSENT_WORD_LEN) &&
        !NaiveContains(spec, absent, K_TRIE_ABSENT_WORD_LEN);
    char invalid[K_TRIE_WORD_CAPACITY];
    for (size_t j = 0; j < spec.wordLens[0]; j++) {
        invalid[j] = spec.words[0][j];
    }
    invalid[0] = K_TRIE_ABSENT_CHAR;
    derived.invalidInsertRejected = !TrieInsert(trie, invalid, spec.wordLens[0]);
}

void FinalizeTrieChecks(TrieDerived& derived)
{
    derived.queryPrefixCountMatches = derived.queryPrefixCount == derived.naiveQueryPrefixCount;
    derived.wordPresentMatches = derived.wordPresent == derived.naiveWordPresent;
    derived.lcpMatchesNaive = derived.lcpLength == derived.naiveLcpLength;
    derived.nodeCountMatches = derived.nodeCount == derived.expectedNodeCount;
    derived.isSane = derived.insertionsSucceeded && derived.prefixCountsMatchNaive &&
        derived.presenceMatchesNaive && derived.queryPrefixCountMatches && derived.wordPresentMatches &&
        derived.lcpMatchesNaive && derived.nodeCountMatches &&
        derived.idempotentInsertHolds && derived.absentWordRejected && derived.invalidInsertRejected;
}

int32_t ResolveTrieResult(TrieOp op, const TrieDerived& derived)
{
    if (op == TrieOp::PREFIX_COUNT) {
        return derived.queryPrefixCount;
    }
    if (op == TrieOp::LONGEST_COMMON_PREFIX) {
        return derived.lcpLength;
    }
    return derived.wordPresent;
}

TrieOutcome SolveTrie(const TrieCaseSpec& spec)
{
    Trie trie = {};
    trie.nodeCount = K_TRIE_ROOT_NODES;
    TrieOutcome outcome;
    ComputeTrieMetrics(spec, trie, outcome);
    ComputeTrieNaiveChecks(spec, trie, outcome);
    FinalizeTrieChecks(outcome.derived);
    outcome.result = ResolveTrieResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetTrieMetricProperties(napi_env env, napi_value result, const TrieDerived& derived)
{
    SetNamedInt32(env, result, "nodeCount", static_cast<int32_t>(derived.nodeCount));
    SetNamedInt32(env, result, "expectedNodeCount", static_cast<int32_t>(derived.expectedNodeCount));
    SetNamedInt32(env, result, "depth", static_cast<int32_t>(derived.depth));
    SetNamedInt32(env, result, "queryPrefixCount", derived.queryPrefixCount);
    SetNamedInt32(env, result, "naiveQueryPrefixCount", derived.naiveQueryPrefixCount);
    SetNamedInt32(env, result, "lcpLength", derived.lcpLength);
    SetNamedInt32(env, result, "naiveLcpLength", derived.naiveLcpLength);
    SetNamedInt32(env, result, "wordPresent", derived.wordPresent);
    SetNamedInt32(env, result, "naiveWordPresent", derived.naiveWordPresent);
}

void SetTrieCheckProperties(napi_env env, napi_value result, const TrieDerived& derived)
{
    SetNamedBool(env, result, "insertionsSucceeded", derived.insertionsSucceeded);
    SetNamedBool(env, result, "prefixCountsMatchNaive", derived.prefixCountsMatchNaive);
    SetNamedBool(env, result, "presenceMatchesNaive", derived.presenceMatchesNaive);
    SetNamedBool(env, result, "queryPrefixCountMatches", derived.queryPrefixCountMatches);
    SetNamedBool(env, result, "wordPresentMatches", derived.wordPresentMatches);
    SetNamedBool(env, result, "lcpMatchesNaive", derived.lcpMatchesNaive);
    SetNamedBool(env, result, "nodeCountMatches", derived.nodeCountMatches);
    SetNamedBool(env, result, "idempotentInsertHolds", derived.idempotentInsertHolds);
    SetNamedBool(env, result, "absentWordRejected", derived.absentWordRejected);
    SetNamedBool(env, result, "invalidInsertRejected", derived.invalidInsertRejected);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

void SetTrieHeaderProperties(napi_env env, napi_value result, const TrieCaseSpec& spec,
    const TrieOutcome& outcome)
{
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_TRIE_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_TRIE_DOMAIN_LABEL);
    SetNamedString(env, result, "op", TrieOpLabel(spec.op));
    SetNamedString(env, result, "description", TrieOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "result", outcome.result);
    SetNamedString(env, result, "query", std::string(spec.query, spec.queryLen));
    const char* sizeCategory = (spec.wordCount <= K_TRIE_CATEGORY_SMALL_MAX)
        ? K_TRIE_CATEGORY_LABEL_SMALL : K_TRIE_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_TRIE_DIFFICULTY_LABEL);
}

bool SetTrieArrayProperties(napi_env env, napi_value result, const TrieCaseSpec& spec,
    const TrieOutcome& outcome)
{
    napi_value lengths = BuildIntArray(env, outcome.wordLengths, spec.wordCount);
    napi_value counts = BuildIntArray(env, outcome.queryPrefixCounts, spec.queryLen + 1);
    if (lengths == nullptr || counts == nullptr) {
        return false;
    }
    if (napi_set_named_property(env, result, "wordLengths", lengths) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, result, "queryPrefixCounts", counts) == napi_ok;
}

napi_value BuildTrieResult(napi_env env, const TrieCaseSpec& spec, const TrieOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetTrieHeaderProperties(env, result, spec, outcome);
    SetTrieMetricProperties(env, result, outcome.derived);
    SetTrieCheckProperties(env, result, outcome.derived);
    SetTrieArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunTrieCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_TRIE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid trie case");
        return nullptr;
    }
    const auto spec = GetTrieCaseSpec(caseIndex);
    const TrieOutcome outcome = SolveTrie(spec);
    return BuildTrieResult(env, spec, outcome);
}

}  // namespace

static napi_value InitTrieSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_TRIE_CASE_COUNT);
    exportNames.reserve(K_TRIE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_TRIE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testTrieCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunTrieCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_trieSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitTrieSuite,
    .nm_modname = "trie_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterTrieSuiteModule(void)
{
    napi_module_register(&g_trieSuiteModule);
}
