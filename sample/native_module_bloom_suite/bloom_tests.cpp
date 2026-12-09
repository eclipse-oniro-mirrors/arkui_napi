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

// This suite exercises a Bloom filter built from three independent uint32
// integer mixes over a fixed word-backed bit array. Each case recomputes every
// bit position with a second division-based hash implementation, packs the
// reference bit set into words and compares, and asserts zero false negatives.
// Probes are provably disjoint, re-insertion is idempotent, and a non-colliding
// probe must be reported absent.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_BLOOM_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Bit Array Cycle ---
constexpr size_t K_BLOOM_MAX_BITS = 256;
constexpr size_t K_BLOOM_MAX_WORDS = 8;
constexpr size_t K_BLOOM_WORD_BITS = 32;
constexpr size_t K_BLOOM_BIT_CYCLE = 3;
constexpr size_t K_BLOOM_BITS_SMALL = 128;
constexpr size_t K_BLOOM_BITS_STEP = 64;

// --- Op Cycle ---
constexpr size_t K_BLOOM_OP_CYCLE = 3;
constexpr size_t K_BLOOM_OP_INDEX_CONTAIN = 0;
constexpr size_t K_BLOOM_OP_INDEX_BIT_COUNT = 1;

// --- Key Sets ---
constexpr size_t K_BLOOM_MAX_INSERT = 20;
constexpr size_t K_BLOOM_INSERT_BASE = 12;
constexpr size_t K_BLOOM_INSERT_STEP = 4;
constexpr size_t K_BLOOM_INSERT_CYCLE = 3;
constexpr size_t K_BLOOM_KEY_STEP = 7;
constexpr size_t K_BLOOM_KEY_MIX = 11;
constexpr size_t K_BLOOM_KEY_MODULUS = 97;
constexpr size_t K_BLOOM_PROBE_COUNT = 16;
constexpr size_t K_BLOOM_PROBE_STEP = 5;
constexpr size_t K_BLOOM_PROBE_MIX = 3;
constexpr size_t K_BLOOM_PROBE_MODULUS = 89;
constexpr size_t K_BLOOM_QUERY_CYCLE = 2;
constexpr size_t K_BLOOM_QUERY_REMAINDER_INSERTED = 0;

// --- Hash Mixes ---
constexpr size_t K_BLOOM_HASH_COUNT = 3;
constexpr size_t K_BLOOM_HASH_INDEX_MIX_A = 1;
constexpr size_t K_BLOOM_HASH_INDEX_MIX_B = 2;
constexpr uint32_t K_FNV_OFFSET_BASIS = 2166136261u;
constexpr uint32_t K_FNV_PRIME = 16777619u;
constexpr uint32_t K_BLOOM_BYTE_MASK = 0xFFu;
constexpr size_t K_BLOOM_BYTE_BITS = 8;
constexpr size_t K_BLOOM_BYTES_PER_KEY = 4;
constexpr uint32_t K_BLOOM_MIX_A1 = 0x7FEB352Du;
constexpr uint32_t K_BLOOM_MIX_A2 = 0x846CA68Bu;
constexpr uint32_t K_BLOOM_MIX_B_SEED = 0x9E3779B9u;
constexpr uint32_t K_BLOOM_MIX_B1 = 0xC2B2AE3Du;
constexpr uint32_t K_BLOOM_SHIFT_16 = 16;
constexpr uint32_t K_BLOOM_SHIFT_15 = 15;
constexpr uint32_t K_BLOOM_SHIFT_13 = 13;
constexpr uint32_t K_BLOOM_DIV_16 = 65536u;
constexpr uint32_t K_BLOOM_DIV_15 = 32768u;
constexpr uint32_t K_BLOOM_DIV_13 = 8192u;
constexpr uint32_t K_BLOOM_DIV_BYTE = 256u;

// --- Integer Basics ---
constexpr int32_t K_INT_ZERO = 0;
constexpr int32_t K_INT_ONE = 1;
constexpr int32_t K_INT_MINUS_ONE = -1;
constexpr uint32_t K_U32_ZERO = 0;
constexpr uint32_t K_U32_ONE = 1;
constexpr int32_t K_BLOOM_PERCENT_SCALE = 100;

// --- Bit Count Category & Difficulty ---
constexpr size_t K_BLOOM_CATEGORY_SMALL_MAX = 128;
const char* const K_BLOOM_CATEGORY_LABEL_SMALL = "small";
const char* const K_BLOOM_CATEGORY_LABEL_LARGE = "large";
const char* const K_BLOOM_DIFFICULTY_LABEL = "triple_hash_bitset";

// --- Op Labels ---
const char* const K_BLOOM_OP_LABEL_CONTAIN = "MIGHT_CONTAIN";
const char* const K_BLOOM_OP_LABEL_BIT_COUNT = "SET_BIT_COUNT";
const char* const K_BLOOM_OP_LABEL_FALSE_POSITIVE = "FALSE_POSITIVE_COUNT";

// --- Op Descriptions ---
const char* const K_BLOOM_OP_DESC_CONTAIN = "1 when the query key might be contained, 0 when definitely absent";
const char* const K_BLOOM_OP_DESC_BIT_COUNT = "number of set bits after inserting the key set";
const char* const K_BLOOM_OP_DESC_FALSE_POSITIVE = "probe keys reported present although provably never inserted";

// --- Domain & Category Labels ---
const char* const K_BLOOM_DOMAIN_LABEL = "probabilistic_set";
const char* const K_BLOOM_CATEGORY_LABEL = "bloom_filter";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class BloomOp {
    MIGHT_CONTAIN,
    SET_BIT_COUNT,
    FALSE_POSITIVE_COUNT,
};

struct BloomCaseSpec {
    std::string name;
    BloomOp op;
    size_t caseNumber;
    size_t bitCount;
    size_t wordCount;
    size_t insertCount;
    int32_t queryKey;
    bool queryWasInserted;
    int32_t insertedKeys[K_BLOOM_MAX_INSERT];
    int32_t probeKeys[K_BLOOM_PROBE_COUNT];
};

struct BloomFilter {
    size_t bitCount;
    size_t wordCount;
    uint32_t words[K_BLOOM_MAX_WORDS];
};

struct BloomReference {
    size_t bitCount;
    bool bits[K_BLOOM_MAX_BITS];
};

struct BloomDerived {
    int32_t setBitCount;
    int32_t refBitCount;
    int32_t slotCollisions;
    int32_t densityPercent;
    int32_t falsePositiveCount;
    int32_t hashMaxError;
    int32_t queryAnswer;
    int32_t absentKey;
    bool noFalseNegatives;
    bool wordsMatchReference;
    bool hashPositionsMatch;
    bool bitCountMatches;
    bool probesDisjoint;
    bool insertIdempotent;
    bool absentKeyRejected;
    bool isSane;
};

struct BloomOutcome {
    int32_t result;
    uint32_t words[K_BLOOM_MAX_WORDS];
    int32_t probeAnswers[K_BLOOM_PROBE_COUNT];
    BloomDerived derived;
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

BloomOp ResolveBloomOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_BLOOM_OP_CYCLE;
    if (cycle == K_BLOOM_OP_INDEX_CONTAIN) {
        return BloomOp::MIGHT_CONTAIN;
    }
    if (cycle == K_BLOOM_OP_INDEX_BIT_COUNT) {
        return BloomOp::SET_BIT_COUNT;
    }
    return BloomOp::FALSE_POSITIVE_COUNT;
}

BloomCaseSpec GetBloomCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    BloomCaseSpec spec;
    spec.name = BuildIndexedName("bloomCase", caseNumber);
    spec.caseNumber = caseNumber;
    const size_t bitCycle = (caseNumber / K_BLOOM_OP_CYCLE) % K_BLOOM_BIT_CYCLE;
    spec.bitCount = K_BLOOM_BITS_SMALL + bitCycle * K_BLOOM_BITS_STEP;
    spec.wordCount = spec.bitCount / K_BLOOM_WORD_BITS;
    spec.insertCount = K_BLOOM_INSERT_BASE + (caseNumber % K_BLOOM_INSERT_CYCLE) * K_BLOOM_INSERT_STEP;
    spec.op = ResolveBloomOp(caseNumber);
    for (size_t i = 0; i < K_BLOOM_MAX_INSERT; i++) {
        spec.insertedKeys[i] =
            static_cast<int32_t>((i * K_BLOOM_KEY_STEP + caseNumber * K_BLOOM_KEY_MIX) % K_BLOOM_KEY_MODULUS);
    }
    for (size_t i = 0; i < K_BLOOM_PROBE_COUNT; i++) {
        spec.probeKeys[i] = static_cast<int32_t>(K_BLOOM_KEY_MODULUS +
            (i * K_BLOOM_PROBE_STEP + caseNumber * K_BLOOM_PROBE_MIX) % K_BLOOM_PROBE_MODULUS);
    }
    spec.queryWasInserted = (caseNumber % K_BLOOM_QUERY_CYCLE) == K_BLOOM_QUERY_REMAINDER_INSERTED;
    spec.queryKey = spec.queryWasInserted ? spec.insertedKeys[caseNumber % spec.insertCount]
        : spec.probeKeys[caseNumber % K_BLOOM_PROBE_COUNT];
    return spec;
}

const char* BloomOpLabel(BloomOp op)
{
    if (op == BloomOp::MIGHT_CONTAIN) {
        return K_BLOOM_OP_LABEL_CONTAIN;
    }
    if (op == BloomOp::SET_BIT_COUNT) {
        return K_BLOOM_OP_LABEL_BIT_COUNT;
    }
    return K_BLOOM_OP_LABEL_FALSE_POSITIVE;
}

const char* BloomOpDescription(BloomOp op)
{
    if (op == BloomOp::MIGHT_CONTAIN) {
        return K_BLOOM_OP_DESC_CONTAIN;
    }
    if (op == BloomOp::SET_BIT_COUNT) {
        return K_BLOOM_OP_DESC_BIT_COUNT;
    }
    return K_BLOOM_OP_DESC_FALSE_POSITIVE;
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

napi_value BuildUint32Array(napi_env env, const uint32_t values[], size_t count)
{
    napi_value array = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, count, &array));
    for (size_t i = 0; i < count; i++) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, values[i], &element));
        NAPI_CALL(env, napi_set_element(env, array, static_cast<uint32_t>(i), element));
    }
    return array;
}

// === Helpers: Hash Mixes & Bit Positions ===

size_t BloomBitPosition(int32_t key, size_t hashIndex, size_t bitCount)
{
    if (bitCount == 0) {
        return 0;
    }
    const uint32_t bits = static_cast<uint32_t>(key);
    uint32_t hash = K_FNV_OFFSET_BASIS;
    if (hashIndex == K_BLOOM_HASH_INDEX_MIX_A) {
        uint32_t mixed = bits;
        mixed ^= mixed >> K_BLOOM_SHIFT_16;
        mixed *= K_BLOOM_MIX_A1;
        mixed ^= mixed >> K_BLOOM_SHIFT_15;
        mixed *= K_BLOOM_MIX_A2;
        mixed ^= mixed >> K_BLOOM_SHIFT_16;
        hash = mixed;
    } else if (hashIndex == K_BLOOM_HASH_INDEX_MIX_B) {
        uint32_t mixed = bits + K_BLOOM_MIX_B_SEED;
        mixed ^= mixed >> K_BLOOM_SHIFT_13;
        mixed *= K_BLOOM_MIX_B1;
        mixed ^= mixed >> K_BLOOM_SHIFT_16;
        hash = mixed;
    } else {
        uint32_t remaining = bits;
        for (size_t i = 0; i < K_BLOOM_BYTES_PER_KEY; i++) {
            hash ^= remaining & K_BLOOM_BYTE_MASK;
            hash *= K_FNV_PRIME;
            remaining >>= K_BLOOM_BYTE_BITS;
        }
    }
    return static_cast<size_t>(hash) % bitCount;
}

// The reference re-derives the mixes with division/remainder instead of shifts/masks so a wiring mistake surfaces.
size_t RefBloomBitPosition(int32_t key, size_t hashIndex, size_t bitCount)
{
    if (bitCount == 0) {
        return 0;
    }
    const uint32_t bits = static_cast<uint32_t>(key);
    uint32_t hash = K_FNV_OFFSET_BASIS;
    if (hashIndex == K_BLOOM_HASH_INDEX_MIX_A) {
        uint32_t mixed = bits;
        mixed = (mixed ^ (mixed / K_BLOOM_DIV_16)) * K_BLOOM_MIX_A1;
        mixed = (mixed ^ (mixed / K_BLOOM_DIV_15)) * K_BLOOM_MIX_A2;
        mixed = mixed ^ (mixed / K_BLOOM_DIV_16);
        hash = mixed;
    } else if (hashIndex == K_BLOOM_HASH_INDEX_MIX_B) {
        uint32_t mixed = bits + K_BLOOM_MIX_B_SEED;
        mixed = (mixed ^ (mixed / K_BLOOM_DIV_13)) * K_BLOOM_MIX_B1;
        mixed = mixed ^ (mixed / K_BLOOM_DIV_16);
        hash = mixed;
    } else {
        uint32_t remaining = bits;
        for (size_t i = 0; i < K_BLOOM_BYTES_PER_KEY; i++) {
            hash = (hash ^ (remaining % K_BLOOM_DIV_BYTE)) * K_FNV_PRIME;
            remaining /= K_BLOOM_DIV_BYTE;
        }
    }
    return static_cast<size_t>(hash) % bitCount;
}

// === Helpers: Word-Backed Filter ===

void BloomInsert(BloomFilter& filter, int32_t key)
{
    for (size_t h = 0; h < K_BLOOM_HASH_COUNT; h++) {
        const size_t pos = BloomBitPosition(key, h, filter.bitCount);
        filter.words[pos / K_BLOOM_WORD_BITS] |= K_U32_ONE << (pos % K_BLOOM_WORD_BITS);
    }
}

bool BloomMightContain(const BloomFilter& filter, int32_t key)
{
    for (size_t h = 0; h < K_BLOOM_HASH_COUNT; h++) {
        const size_t pos = BloomBitPosition(key, h, filter.bitCount);
        const uint32_t mask = K_U32_ONE << (pos % K_BLOOM_WORD_BITS);
        if ((filter.words[pos / K_BLOOM_WORD_BITS] & mask) == K_U32_ZERO) {
            return false;
        }
    }
    return true;
}

void ReferenceInsert(BloomReference& ref, int32_t key)
{
    for (size_t h = 0; h < K_BLOOM_HASH_COUNT; h++) {
        ref.bits[RefBloomBitPosition(key, h, ref.bitCount)] = true;
    }
}

int32_t Popcount32(uint32_t value)
{
    int32_t count = K_INT_ZERO;
    uint32_t remaining = value;
    while (remaining != K_U32_ZERO) {
        remaining &= remaining - K_U32_ONE;
        count++;
    }
    return count;
}

bool WordsMatchReference(const BloomFilter& filter, const BloomReference& ref)
{
    for (size_t w = 0; w < filter.wordCount; w++) {
        uint32_t packed = K_U32_ZERO;
        for (size_t b = 0; b < K_BLOOM_WORD_BITS; b++) {
            if (ref.bits[w * K_BLOOM_WORD_BITS + b]) {
                packed |= K_U32_ONE << b;
            }
        }
        if (filter.words[w] != packed) {
            return false;
        }
    }
    return true;
}

// === Helpers: Cross-Model Checks ===

int32_t HashMaxErrorForKeys(const int32_t keys[], size_t count, size_t bitCount)
{
    int32_t worst = K_INT_ZERO;
    for (size_t i = 0; i < count; i++) {
        for (size_t h = 0; h < K_BLOOM_HASH_COUNT; h++) {
            const size_t left = BloomBitPosition(keys[i], h, bitCount);
            const size_t right = RefBloomBitPosition(keys[i], h, bitCount);
            const int32_t diff = static_cast<int32_t>((left > right) ? left - right : right - left);
            if (diff > worst) {
                worst = diff;
            }
        }
    }
    return worst;
}

bool VerifyInsertIdempotence(const BloomCaseSpec& spec, BloomFilter& filter)
{
    uint32_t snapshot[K_BLOOM_MAX_WORDS];
    for (size_t i = 0; i < K_BLOOM_MAX_WORDS; i++) {
        snapshot[i] = filter.words[i];
    }
    for (size_t i = 0; i < spec.insertCount; i++) {
        BloomInsert(filter, spec.insertedKeys[i]);
    }
    for (size_t i = 0; i < K_BLOOM_MAX_WORDS; i++) {
        if (filter.words[i] != snapshot[i]) {
            return false;
        }
    }
    return true;
}

// === Helpers: Derived Metrics ===

void ComputeBloomMetrics(const BloomCaseSpec& spec, const BloomFilter& filter, const BloomReference& ref,
    BloomOutcome& outcome)
{
    BloomDerived& derived = outcome.derived;
    for (size_t i = 0; i < K_BLOOM_MAX_WORDS; i++) {
        outcome.words[i] = filter.words[i];
    }
    derived.setBitCount = K_INT_ZERO;
    for (size_t i = 0; i < filter.wordCount; i++) {
        derived.setBitCount += Popcount32(filter.words[i]);
    }
    derived.refBitCount = K_INT_ZERO;
    for (size_t i = 0; i < ref.bitCount; i++) {
        derived.refBitCount += ref.bits[i] ? K_INT_ONE : K_INT_ZERO;
    }
    derived.slotCollisions = static_cast<int32_t>(spec.insertCount * K_BLOOM_HASH_COUNT) - derived.setBitCount;
    derived.densityPercent = derived.setBitCount * K_BLOOM_PERCENT_SCALE / static_cast<int32_t>(spec.bitCount);
    derived.falsePositiveCount = K_INT_ZERO;
    derived.absentKey = K_INT_MINUS_ONE;
    for (size_t i = 0; i < K_BLOOM_PROBE_COUNT; i++) {
        outcome.probeAnswers[i] = BloomMightContain(filter, spec.probeKeys[i]) ? K_INT_ONE : K_INT_ZERO;
        if (outcome.probeAnswers[i] == K_INT_ONE) {
            derived.falsePositiveCount++;
        } else if (derived.absentKey == K_INT_MINUS_ONE) {
            derived.absentKey = spec.probeKeys[i];
        }
    }
    derived.queryAnswer = BloomMightContain(filter, spec.queryKey) ? K_INT_ONE : K_INT_ZERO;
    derived.hashMaxError = HashMaxErrorForKeys(spec.insertedKeys, spec.insertCount, spec.bitCount);
    const int32_t probeError = HashMaxErrorForKeys(spec.probeKeys, K_BLOOM_PROBE_COUNT, spec.bitCount);
    if (probeError > derived.hashMaxError) {
        derived.hashMaxError = probeError;
    }
}

void FinalizeBloomChecks(const BloomCaseSpec& spec, BloomFilter& filter, const BloomReference& ref,
    BloomDerived& derived)
{
    derived.noFalseNegatives = true;
    for (size_t i = 0; i < spec.insertCount; i++) {
        if (!BloomMightContain(filter, spec.insertedKeys[i])) {
            derived.noFalseNegatives = false;
        }
    }
    derived.probesDisjoint = true;
    for (size_t i = 0; i < K_BLOOM_PROBE_COUNT; i++) {
        for (size_t j = 0; j < spec.insertCount; j++) {
            if (spec.probeKeys[i] == spec.insertedKeys[j]) {
                derived.probesDisjoint = false;
            }
        }
    }
    derived.wordsMatchReference = WordsMatchReference(filter, ref);
    derived.hashPositionsMatch = derived.hashMaxError == K_INT_ZERO;
    derived.bitCountMatches = derived.setBitCount == derived.refBitCount;
    derived.insertIdempotent = VerifyInsertIdempotence(spec, filter);
    derived.absentKeyRejected = derived.absentKey != K_INT_MINUS_ONE && !BloomMightContain(filter, derived.absentKey);
    derived.isSane = derived.noFalseNegatives && derived.wordsMatchReference && derived.hashPositionsMatch &&
        derived.bitCountMatches && derived.probesDisjoint && derived.insertIdempotent && derived.absentKeyRejected;
}

int32_t ResolveBloomResult(BloomOp op, const BloomDerived& derived)
{
    if (op == BloomOp::MIGHT_CONTAIN) {
        return derived.queryAnswer;
    }
    if (op == BloomOp::SET_BIT_COUNT) {
        return derived.setBitCount;
    }
    return derived.falsePositiveCount;
}

BloomOutcome SolveBloom(const BloomCaseSpec& spec)
{
    BloomFilter filter = {};
    BloomReference ref = {};
    filter.bitCount = spec.bitCount;
    filter.wordCount = spec.wordCount;
    ref.bitCount = spec.bitCount;
    for (size_t i = 0; i < spec.insertCount; i++) {
        BloomInsert(filter, spec.insertedKeys[i]);
        ReferenceInsert(ref, spec.insertedKeys[i]);
    }
    BloomOutcome outcome;
    ComputeBloomMetrics(spec, filter, ref, outcome);
    FinalizeBloomChecks(spec, filter, ref, outcome.derived);
    outcome.result = ResolveBloomResult(spec.op, outcome.derived);
    return outcome;
}

// === Result Building ===

void SetBloomMetricProperties(napi_env env, napi_value result, const BloomDerived& derived)
{
    SetNamedInt32(env, result, "setBitCount", derived.setBitCount);
    SetNamedInt32(env, result, "refBitCount", derived.refBitCount);
    SetNamedInt32(env, result, "slotCollisions", derived.slotCollisions);
    SetNamedInt32(env, result, "densityPercent", derived.densityPercent);
    SetNamedInt32(env, result, "falsePositiveCount", derived.falsePositiveCount);
    SetNamedInt32(env, result, "hashMaxError", derived.hashMaxError);
    SetNamedInt32(env, result, "queryAnswer", derived.queryAnswer);
    SetNamedInt32(env, result, "absentKey", derived.absentKey);
}

void SetBloomCheckProperties(napi_env env, napi_value result, const BloomDerived& derived)
{
    SetNamedBool(env, result, "noFalseNegatives", derived.noFalseNegatives);
    SetNamedBool(env, result, "wordsMatchReference", derived.wordsMatchReference);
    SetNamedBool(env, result, "hashPositionsMatch", derived.hashPositionsMatch);
    SetNamedBool(env, result, "bitCountMatches", derived.bitCountMatches);
    SetNamedBool(env, result, "probesDisjoint", derived.probesDisjoint);
    SetNamedBool(env, result, "insertIdempotent", derived.insertIdempotent);
    SetNamedBool(env, result, "absentKeyRejected", derived.absentKeyRejected);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

bool SetBloomArrayProperties(napi_env env, napi_value result, const BloomCaseSpec& spec,
    const BloomOutcome& outcome)
{
    napi_value inserted = BuildIntArray(env, spec.insertedKeys, spec.insertCount);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "insertedKeys", inserted), false);
    napi_value probes = BuildIntArray(env, spec.probeKeys, K_BLOOM_PROBE_COUNT);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "probeKeys", probes), false);
    napi_value answers = BuildIntArray(env, outcome.probeAnswers, K_BLOOM_PROBE_COUNT);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "probeAnswers", answers), false);
    napi_value words = BuildUint32Array(env, outcome.words, spec.wordCount);
    return napi_set_named_property(env, result, "words", words) == napi_ok;
}

napi_value BuildBloomResult(napi_env env, const BloomCaseSpec& spec, const BloomOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_BLOOM_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_BLOOM_DOMAIN_LABEL);
    SetNamedString(env, result, "op", BloomOpLabel(spec.op));
    SetNamedString(env, result, "description", BloomOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "bitCount", static_cast<int32_t>(spec.bitCount));
    SetNamedInt32(env, result, "insertCount", static_cast<int32_t>(spec.insertCount));
    SetNamedInt32(env, result, "queryKey", spec.queryKey);
    SetNamedBool(env, result, "queryWasInserted", spec.queryWasInserted);
    SetNamedInt32(env, result, "result", outcome.result);
    const char* sizeCategory = (spec.bitCount <= K_BLOOM_CATEGORY_SMALL_MAX)
        ? K_BLOOM_CATEGORY_LABEL_SMALL : K_BLOOM_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "sizeCategory", sizeCategory);
    SetNamedString(env, result, "difficultyLabel", K_BLOOM_DIFFICULTY_LABEL);
    SetBloomMetricProperties(env, result, outcome.derived);
    SetBloomCheckProperties(env, result, outcome.derived);
    SetBloomArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunBloomCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_BLOOM_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid bloom case");
        return nullptr;
    }
    const auto spec = GetBloomCaseSpec(caseIndex);
    const BloomOutcome outcome = SolveBloom(spec);
    return BuildBloomResult(env, spec, outcome);
}

}  // namespace

static napi_value InitBloomSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_BLOOM_CASE_COUNT);
    exportNames.reserve(K_BLOOM_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_BLOOM_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testBloomCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunBloomCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_bloomSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitBloomSuite,
    .nm_modname = "bloom_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterBloomSuiteModule(void)
{
    napi_module_register(&g_bloomSuiteModule);
}
