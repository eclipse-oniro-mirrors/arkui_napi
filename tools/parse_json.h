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

#ifndef PARSE_JSON_H
#define PARSE_JSON_H

#include <map>
#include <set>
#include <string>
#include <vector>

#include "api_meta.h"
#include "error_codes.h"

namespace ohos::check {

/**
 * @brief Parses the legal-API whitelist (ApiMeta list + inheritance map), normalizing
 * declarations on the way in (type decls, method/field shapes, "unnamed" classNames).
 */
CheckErrorCode ParseLegalApiList(
    const std::string& resultFile,
    std::vector<ApiMeta>& legalApiList,
    std::map<std::string, std::string>& inheritMap
);

/**
 * @brief Parses the check list {"kit1": ["file1", "file2"], ...}
 */
CheckErrorCode ParseKitToCheckFiles(
    const std::string& jsonFile,
    std::map<std::string, std::vector<std::string>>& kitFileMap
);

/**
 * @brief Collects the canonical module names ('@'-prefixed) declared in a whitelist json,
 * used by scan-dir mode to build the module-to-kit reverse lookup.
 */
CheckErrorCode CollectModuleNames(
    const std::string& jsonFile,
    std::set<std::string>& moduleNames
);

// One module-map entry.
struct ModuleMapEntry {
    std::string kit;                      // owning kit from the sheet (informational)
    std::vector<std::string> files;       // device paths exactly as written in the map
    // files under /system/lib64/module (so, incl. ani) or /system/etc/abc (abc), normalized
    // to module-dir-relative paths ("file/libphotoaccesshelpernative.z.so" ->
    // "file/libphotoaccesshelpernative.so"); requireNapi-loadable candidates, map order.
    std::vector<std::string> moduleFiles;
    // Non-empty when files exist but none is a requireNapi module binary (framework abc,
    // platformsdk, plain system library...): the module cannot be loaded, only judged.
    std::string nonModuleReason;
};

// Parsed module map: d.ts module name -> its real binary files. Solves the two lookups
// the file-name convention cannot express (many d.ts modules backed by one renamed/shared
// so, and modules whose real entry is an abc / a non-module library).
struct ParsedModuleMap {
    std::map<std::string, ModuleMapEntry> modules;  // key: lowercased module name
    // module-dir rel path (normalized like ModuleMapEntry::moduleFiles) -> owner module
    // names as written in the map: the alias set used when one file backs several modules.
    std::map<std::string, std::set<std::string>> fileOwners;

    const ModuleMapEntry* Find(const std::string& lowerModuleName) const
    {
        auto it = modules.find(lowerModuleName);
        return it == modules.end() ? nullptr : &it->second;
    }
    bool Empty() const { return modules.empty(); }
};

/**
 * @brief Normalizes a module-dir-relative or device path to the rel form used as the
 * fileOwners/moduleFiles key: lowercase, "/system/lib64/module/" and "/system/etc/abc/"
 * prefixes stripped, ".z.so" reduced to ".so". Returns false for paths outside those
 * two roots (not a requireNapi module binary).
 */
bool NormalizeModuleFileRel(const std::string& devicePath, std::string& rel);

/**
 * @brief Classifies a mapped device path that is not a module binary into a short reason
 * ("framework abc (not requireNapi-loadable)" / "platformsdk library" / ...), used for
 * the unsupported-module report.
 */
std::string NonModuleFileReason(const std::string& devicePath);

/**
 * @brief Parses the module map json {"modules": {name: {kit, files[]}}}.
 */
CheckErrorCode ParseModuleMap(
    const std::string& jsonFile,
    ParsedModuleMap& moduleMap
);

/**
 * @brief Writes the result json: IllegalApis, plus the DeprecatedModules section when
 * non-empty (deprecated entries never mix into IllegalApis).
 */
CheckErrorCode SaveIllegalApiToJson(
    const std::string& outputFilePath,
    const std::map<std::string, std::map<std::string, std::vector<ApiMeta>>>& illegalMap,
    const std::map<std::string, std::map<std::string, std::vector<ApiMeta>>>& deprecatedMap = {}
);

/**
 * @brief Writes the unknown-module json: the UnknownModules array (scan-dir .so files
 * with no whitelist registration). Written to a dedicated file next to the result json;
 * skipped entirely when the list is empty (no file is created), matching the
 * omit-when-empty contract of the old single result json.
 */
CheckErrorCode SaveUnknownModulesToJson(
    const std::string& outputFilePath,
    const std::vector<std::string>& unknownModules
);

/**
 * @brief Writes the unsupported-module json: {"UnsupportedModules": {module: reason}} -
 * modules whose mapped binaries are not requireNapi-loadable (framework abc, platformsdk,
 * NA) or are absent from the scan dir. Same omit-when-empty contract as the
 * unknown-module json; the section is informational and never affects the exit code.
 */
CheckErrorCode SaveUnsupportedModulesToJson(
    const std::string& outputFilePath,
    const std::vector<std::pair<std::string, std::string>>& unsupportedModules
);

}

#endif
