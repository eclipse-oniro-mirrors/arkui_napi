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

// This suite builds a binary Merkle tree over deterministic integer leaves and
// exercises inclusion proofs. Each case recomputes the root from the leaf hash
// plus the sibling path, verifies every leaf proof rather than only the queried
// one, and checks two negative paths: a tampered leaf and a tampered proof
// element must both fail to reproduce the committed root. Hashing uses FNV-1a
// over a little-endian byte serialization, so no external crypto is required.

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_MERKLE_CASE_COUNT = 24;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Tree Shape ---
constexpr size_t K_MERKLE_MAX_LEAVES = 32;
constexpr size_t K_MERKLE_MAX_NODES = K_MERKLE_MAX_LEAVES * 2;
constexpr size_t K_MERKLE_MAX_DEPTH = 5;
constexpr size_t K_MERKLE_LEAF_CYCLE = 3;
constexpr size_t K_MERKLE_LEAVES_SMALL = 8;
constexpr size_t K_MERKLE_LEAVES_MEDIUM = 16;
constexpr size_t K_MERKLE_LEAVES_LARGE = 32;
constexpr size_t K_MERKLE_LEAF_INDEX_SMALL = 0;
constexpr size_t K_MERKLE_LEAF_INDEX_MEDIUM = 1;
constexpr size_t K_MERKLE_ROOT_INDEX = 1;
constexpr size_t K_MERKLE_TREE_BASE = 2;

// --- Op Cycle ---
constexpr size_t K_MERKLE_OP_CYCLE = 3;
constexpr size_t K_MERKLE_OP_INDEX_ROOT = 0;
constexpr size_t K_MERKLE_OP_INDEX_PROOF_LENGTH = 1;
constexpr size_t K_MERKLE_OP_INDEX_LEAF = 2;

// --- Leaf Generation ---
constexpr size_t K_LEAF_VALUE_STEP = 37;
constexpr size_t K_LEAF_CASE_MIX = 101;
constexpr size_t K_LEAF_MODULUS = 100003;

// --- FNV-1a Parameters ---
constexpr uint32_t K_FNV_OFFSET_BASIS = 2166136261u;
constexpr uint32_t K_FNV_PRIME = 16777619u;
constexpr size_t K_BYTES_PER_U32 = 4;
constexpr size_t K_HASH_PAIR_WORDS = 2;
constexpr size_t K_HASH_PAIR_BYTES = K_BYTES_PER_U32 * K_HASH_PAIR_WORDS;
constexpr size_t K_BYTE_BITS = 8;
constexpr uint32_t K_BYTE_MASK = 0xFFu;

// --- Proof Direction ---
constexpr uint8_t K_SIBLING_ON_RIGHT = 0;
constexpr uint8_t K_SIBLING_ON_LEFT = 1;
constexpr uint32_t K_TAMPER_DELTA = 1;

// --- Tree Category ---
constexpr size_t K_MERKLE_CATEGORY_SMALL_MAX = 8;
const char* const K_MERKLE_CATEGORY_LABEL_SMALL = "small";
const char* const K_MERKLE_CATEGORY_LABEL_LARGE = "large";
const char* const K_MERKLE_DIFFICULTY_LABEL = "logarithmic_proof";

// --- Op Labels ---
const char* const K_MERKLE_OP_LABEL_ROOT = "ROOT_HASH";
const char* const K_MERKLE_OP_LABEL_PROOF_LENGTH = "PROOF_LENGTH";
const char* const K_MERKLE_OP_LABEL_LEAF = "LEAF_HASH";

// --- Op Descriptions ---
const char* const K_MERKLE_OP_DESC_ROOT = "committed Merkle root of the leaf set";
const char* const K_MERKLE_OP_DESC_PROOF_LENGTH = "number of sibling hashes in the inclusion proof";
const char* const K_MERKLE_OP_DESC_LEAF = "FNV-1a hash of the queried leaf value";

// --- Domain & Category Labels ---
const char* const K_MERKLE_DOMAIN_LABEL = "hash_tree";
const char* const K_MERKLE_CATEGORY_LABEL = "merkle_proof";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === CaseSpec ===

enum class MerkleOp {
    ROOT_HASH,
    PROOF_LENGTH,
    LEAF_HASH,
};

struct MerkleCaseSpec {
    std::string name;
    MerkleOp op;
    size_t caseNumber;
    size_t leafCount;
    size_t queryIndex;
    size_t depth;
    int32_t leaves[K_MERKLE_MAX_LEAVES];
};

struct MerkleProof {
    uint32_t siblings[K_MERKLE_MAX_DEPTH];
    uint8_t directions[K_MERKLE_MAX_DEPTH];
    size_t length;
};

struct MerkleDerived {
    uint32_t root;
    uint32_t leafHash;
    uint32_t rebuiltRoot;
    uint32_t tamperedLeafRoot;
    uint32_t tamperedProofRoot;
    size_t nodeCount;
    size_t verifiedProofCount;
    bool proofVerifies;
    bool allProofsVerify;
    bool tamperedLeafRejected;
    bool tamperedProofRejected;
    bool rebuildStable;
    bool isSane;
};

struct MerkleOutcome {
    uint32_t result;
    uint32_t nodes[K_MERKLE_MAX_NODES];
    MerkleProof proof;
    MerkleDerived derived;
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

size_t ResolveLeafCount(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_MERKLE_LEAF_CYCLE;
    if (cycle == K_MERKLE_LEAF_INDEX_SMALL) {
        return K_MERKLE_LEAVES_SMALL;
    }
    if (cycle == K_MERKLE_LEAF_INDEX_MEDIUM) {
        return K_MERKLE_LEAVES_MEDIUM;
    }
    return K_MERKLE_LEAVES_LARGE;
}

size_t TreeDepthOf(size_t leafCount)
{
    size_t depth = 0;
    size_t remaining = leafCount;
    while (remaining > K_MERKLE_ROOT_INDEX) {
        remaining /= K_MERKLE_TREE_BASE;
        depth++;
    }
    return depth;
}

MerkleOp ResolveMerkleOp(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_MERKLE_OP_CYCLE;
    if (cycle == K_MERKLE_OP_INDEX_ROOT) {
        return MerkleOp::ROOT_HASH;
    }
    if (cycle == K_MERKLE_OP_INDEX_PROOF_LENGTH) {
        return MerkleOp::PROOF_LENGTH;
    }
    return MerkleOp::LEAF_HASH;
}

MerkleCaseSpec GetMerkleCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    MerkleCaseSpec spec;
    spec.name = BuildIndexedName("merkleCase", caseNumber);
    spec.caseNumber = caseNumber;
    spec.leafCount = ResolveLeafCount(caseNumber);
    spec.queryIndex = (caseNumber - K_FIRST_CASE_NUMBER) % spec.leafCount;
    spec.depth = TreeDepthOf(spec.leafCount);
    spec.op = ResolveMerkleOp(caseNumber);
    for (size_t i = 0; i < K_MERKLE_MAX_LEAVES; i++) {
        spec.leaves[i] = 0;
    }
    for (size_t i = 0; i < spec.leafCount; i++) {
        const size_t mixed = i * K_LEAF_VALUE_STEP + caseNumber * K_LEAF_CASE_MIX;
        spec.leaves[i] = static_cast<int32_t>(mixed % K_LEAF_MODULUS);
    }
    return spec;
}

const char* MerkleOpLabel(MerkleOp op)
{
    if (op == MerkleOp::ROOT_HASH) {
        return K_MERKLE_OP_LABEL_ROOT;
    }
    if (op == MerkleOp::PROOF_LENGTH) {
        return K_MERKLE_OP_LABEL_PROOF_LENGTH;
    }
    return K_MERKLE_OP_LABEL_LEAF;
}

const char* MerkleOpDescription(MerkleOp op)
{
    if (op == MerkleOp::ROOT_HASH) {
        return K_MERKLE_OP_DESC_ROOT;
    }
    if (op == MerkleOp::PROOF_LENGTH) {
        return K_MERKLE_OP_DESC_PROOF_LENGTH;
    }
    return K_MERKLE_OP_DESC_LEAF;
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

bool SetNamedUint32(napi_env env, napi_value object, const char* name, uint32_t value)
{
    napi_value napiValue = nullptr;
    if (napi_create_uint32(env, value, &napiValue) != napi_ok) {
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

napi_value BuildInt32Array(napi_env env, const int32_t values[], size_t count)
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

// === Helpers: FNV-1a Hashing ===

uint32_t Fnv1aBytes(const uint8_t bytes[], size_t count)
{
    uint32_t hash = K_FNV_OFFSET_BASIS;
    for (size_t i = 0; i < count; i++) {
        hash ^= static_cast<uint32_t>(bytes[i]);
        hash *= K_FNV_PRIME;
    }
    return hash;
}

void AppendUint32(uint32_t value, uint8_t output[], size_t offset)
{
    for (size_t i = 0; i < K_BYTES_PER_U32; i++) {
        output[offset + i] = static_cast<uint8_t>((value >> (i * K_BYTE_BITS)) & K_BYTE_MASK);
    }
}

uint32_t HashLeafValue(int32_t value)
{
    uint8_t bytes[K_BYTES_PER_U32];
    AppendUint32(static_cast<uint32_t>(value), bytes, 0);
    return Fnv1aBytes(bytes, K_BYTES_PER_U32);
}

uint32_t HashPair(uint32_t left, uint32_t right)
{
    uint8_t bytes[K_HASH_PAIR_BYTES];
    AppendUint32(left, bytes, 0);
    AppendUint32(right, bytes, K_BYTES_PER_U32);
    return Fnv1aBytes(bytes, K_HASH_PAIR_BYTES);
}

// === Helpers: Tree Construction ===

void BuildMerkleTree(const MerkleCaseSpec& spec, uint32_t nodes[])
{
    for (size_t i = 0; i < K_MERKLE_MAX_NODES; i++) {
        nodes[i] = 0;
    }
    for (size_t i = 0; i < spec.leafCount; i++) {
        nodes[spec.leafCount + i] = HashLeafValue(spec.leaves[i]);
    }
    for (size_t idx = spec.leafCount - 1; idx >= K_MERKLE_ROOT_INDEX; idx--) {
        nodes[idx] = HashPair(nodes[idx * K_MERKLE_TREE_BASE], nodes[idx * K_MERKLE_TREE_BASE + 1]);
    }
}

void BuildMerkleProof(const uint32_t nodes[], size_t leafCount, size_t queryIndex, MerkleProof& proof)
{
    proof.length = 0;
    size_t idx = leafCount + queryIndex;
    while (idx > K_MERKLE_ROOT_INDEX) {
        const size_t sibling = idx ^ K_MERKLE_ROOT_INDEX;
        proof.siblings[proof.length] = nodes[sibling];
        const bool isLeftChild = (idx % K_MERKLE_TREE_BASE) == 0;
        proof.directions[proof.length] = isLeftChild ? K_SIBLING_ON_RIGHT : K_SIBLING_ON_LEFT;
        proof.length++;
        idx /= K_MERKLE_TREE_BASE;
    }
}

uint32_t RootFromProof(uint32_t leafHash, const MerkleProof& proof)
{
    uint32_t hash = leafHash;
    for (size_t i = 0; i < proof.length; i++) {
        if (proof.directions[i] == K_SIBLING_ON_RIGHT) {
            hash = HashPair(hash, proof.siblings[i]);
        } else {
            hash = HashPair(proof.siblings[i], hash);
        }
    }
    return hash;
}

size_t CountVerifiedProofs(const uint32_t nodes[], size_t leafCount)
{
    size_t verified = 0;
    for (size_t i = 0; i < leafCount; i++) {
        MerkleProof proof;
        BuildMerkleProof(nodes, leafCount, i, proof);
        if (RootFromProof(nodes[leafCount + i], proof) == nodes[K_MERKLE_ROOT_INDEX]) {
            verified++;
        }
    }
    return verified;
}

// === Helpers: Negative Paths ===

bool TamperedLeafRejected(const MerkleCaseSpec& spec, const MerkleProof& proof, uint32_t root,
    uint32_t* tamperedRoot)
{
    const int32_t altered = spec.leaves[spec.queryIndex] + static_cast<int32_t>(K_TAMPER_DELTA);
    *tamperedRoot = RootFromProof(HashLeafValue(altered), proof);
    return *tamperedRoot != root;
}

bool TamperedProofRejected(uint32_t leafHash, const MerkleProof& proof, uint32_t root,
    uint32_t* tamperedRoot)
{
    MerkleProof altered = proof;
    altered.siblings[0] ^= K_TAMPER_DELTA;
    *tamperedRoot = RootFromProof(leafHash, altered);
    return *tamperedRoot != root;
}

// === Helpers: Derived Metrics ===

void ComputeMerkleMetrics(const MerkleCaseSpec& spec, MerkleOutcome& outcome)
{
    uint32_t rebuilt[K_MERKLE_MAX_NODES];
    BuildMerkleTree(spec, rebuilt);
    MerkleDerived& derived = outcome.derived;
    derived.root = outcome.nodes[K_MERKLE_ROOT_INDEX];
    derived.leafHash = outcome.nodes[spec.leafCount + spec.queryIndex];
    derived.rebuiltRoot = rebuilt[K_MERKLE_ROOT_INDEX];
    derived.nodeCount = spec.leafCount * K_MERKLE_TREE_BASE - K_MERKLE_ROOT_INDEX;
    derived.verifiedProofCount = CountVerifiedProofs(outcome.nodes, spec.leafCount);
    derived.proofVerifies = RootFromProof(derived.leafHash, outcome.proof) == derived.root;
    derived.tamperedLeafRejected =
        TamperedLeafRejected(spec, outcome.proof, derived.root, &derived.tamperedLeafRoot);
    derived.tamperedProofRejected =
        TamperedProofRejected(derived.leafHash, outcome.proof, derived.root, &derived.tamperedProofRoot);
}

void FinalizeMerkleChecks(const MerkleCaseSpec& spec, MerkleDerived& derived)
{
    derived.allProofsVerify = derived.verifiedProofCount == spec.leafCount;
    derived.rebuildStable = derived.rebuiltRoot == derived.root;
    derived.isSane = derived.proofVerifies && derived.allProofsVerify && derived.tamperedLeafRejected &&
        derived.tamperedProofRejected && derived.rebuildStable;
}

uint32_t ResolveMerkleResult(MerkleOp op, const MerkleOutcome& outcome)
{
    if (op == MerkleOp::ROOT_HASH) {
        return outcome.derived.root;
    }
    if (op == MerkleOp::PROOF_LENGTH) {
        return static_cast<uint32_t>(outcome.proof.length);
    }
    return outcome.derived.leafHash;
}

MerkleOutcome SolveMerkle(const MerkleCaseSpec& spec)
{
    MerkleOutcome outcome;
    BuildMerkleTree(spec, outcome.nodes);
    BuildMerkleProof(outcome.nodes, spec.leafCount, spec.queryIndex, outcome.proof);
    ComputeMerkleMetrics(spec, outcome);
    FinalizeMerkleChecks(spec, outcome.derived);
    outcome.result = ResolveMerkleResult(spec.op, outcome);
    return outcome;
}

// === Result Building ===

void SetMerkleMetricProperties(napi_env env, napi_value result, const MerkleDerived& derived)
{
    SetNamedUint32(env, result, "rootHash", derived.root);
    SetNamedUint32(env, result, "leafHash", derived.leafHash);
    SetNamedUint32(env, result, "rebuiltRoot", derived.rebuiltRoot);
    SetNamedUint32(env, result, "tamperedLeafRoot", derived.tamperedLeafRoot);
    SetNamedUint32(env, result, "tamperedProofRoot", derived.tamperedProofRoot);
    SetNamedInt32(env, result, "nodeCount", static_cast<int32_t>(derived.nodeCount));
    SetNamedInt32(env, result, "verifiedProofCount", static_cast<int32_t>(derived.verifiedProofCount));
}

void SetMerkleCheckProperties(napi_env env, napi_value result, const MerkleDerived& derived)
{
    SetNamedBool(env, result, "proofVerifies", derived.proofVerifies);
    SetNamedBool(env, result, "allProofsVerify", derived.allProofsVerify);
    SetNamedBool(env, result, "tamperedLeafRejected", derived.tamperedLeafRejected);
    SetNamedBool(env, result, "tamperedProofRejected", derived.tamperedProofRejected);
    SetNamedBool(env, result, "rebuildStable", derived.rebuildStable);
    SetNamedBool(env, result, "isSane", derived.isSane);
}

bool SetMerkleArrayProperties(napi_env env, napi_value result, const MerkleCaseSpec& spec,
    const MerkleOutcome& outcome)
{
    napi_value leaves = BuildInt32Array(env, spec.leaves, spec.leafCount);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "leaves", leaves), false);
    napi_value nodes = BuildUint32Array(env, outcome.nodes, spec.leafCount * K_MERKLE_TREE_BASE);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "nodes", nodes), false);
    napi_value siblings = BuildUint32Array(env, outcome.proof.siblings, outcome.proof.length);
    NAPI_CALL_BASE(env, napi_set_named_property(env, result, "proofSiblings", siblings), false);
    napi_value directions = nullptr;
    NAPI_CALL_BASE(env, napi_create_array_with_length(env, outcome.proof.length, &directions), false);
    for (size_t i = 0; i < outcome.proof.length; i++) {
        napi_value element = nullptr;
        NAPI_CALL_BASE(env, napi_create_int32(env, static_cast<int32_t>(outcome.proof.directions[i]), &element),
            false);
        NAPI_CALL_BASE(env, napi_set_element(env, directions, static_cast<uint32_t>(i), element), false);
    }
    return napi_set_named_property(env, result, "proofDirections", directions) == napi_ok;
}

napi_value BuildMerkleResult(napi_env env, const MerkleCaseSpec& spec, const MerkleOutcome& outcome)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "category", K_MERKLE_CATEGORY_LABEL);
    SetNamedString(env, result, "domain", K_MERKLE_DOMAIN_LABEL);
    SetNamedString(env, result, "op", MerkleOpLabel(spec.op));
    SetNamedString(env, result, "description", MerkleOpDescription(spec.op));
    SetNamedInt32(env, result, "caseNumber", static_cast<int32_t>(spec.caseNumber));
    SetNamedInt32(env, result, "leafCount", static_cast<int32_t>(spec.leafCount));
    SetNamedInt32(env, result, "queryIndex", static_cast<int32_t>(spec.queryIndex));
    SetNamedInt32(env, result, "depth", static_cast<int32_t>(spec.depth));
    SetNamedUint32(env, result, "result", outcome.result);
    const char* treeCategory = (spec.leafCount <= K_MERKLE_CATEGORY_SMALL_MAX)
        ? K_MERKLE_CATEGORY_LABEL_SMALL : K_MERKLE_CATEGORY_LABEL_LARGE;
    SetNamedString(env, result, "treeCategory", treeCategory);
    SetNamedString(env, result, "difficultyLabel", K_MERKLE_DIFFICULTY_LABEL);
    SetMerkleMetricProperties(env, result, outcome.derived);
    SetMerkleCheckProperties(env, result, outcome.derived);
    SetMerkleArrayProperties(env, result, spec, outcome);
    return result;
}

// === Test Entry ===

static napi_value RunMerkleCase(napi_env env, napi_callback_info info)
{
    void* data = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
    const size_t caseIndex = GetCaseIndex(data);
    if (caseIndex >= K_MERKLE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid merkle case");
        return nullptr;
    }
    const auto spec = GetMerkleCaseSpec(caseIndex);
    const MerkleOutcome outcome = SolveMerkle(spec);
    return BuildMerkleResult(env, spec, outcome);
}

}  // namespace

static napi_value InitMerkleSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_MERKLE_CASE_COUNT);
    exportNames.reserve(K_MERKLE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_MERKLE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testMerkleCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunMerkleCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_merkleSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitMerkleSuite,
    .nm_modname = "merkle_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterMerkleSuiteModule(void)
{
    napi_module_register(&g_merkleSuiteModule);
}