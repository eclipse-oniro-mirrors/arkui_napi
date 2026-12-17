# NAPI 差异知识

本文记录异步操作、引用管理、API 行为差异和错误处理的 OpenHarmony 差异点。公共与 inner API 的受众、声明到发布流程、ABI 与 versionscript 维护规则以 `docs/knowledge/api-surface.md` 为准。与 Node.js N-API 一致的基础概念不再展开。引擎与 Ark 实现见 `docs/knowledge/engine.md`，构建见 `docs/knowledge/build-platform.md`。

## 与 Node.js N-API 的关键差异

### 异步操作

| 概念 | Node.js N-API | OpenHarmony NAPI | 影响 |
|---|---|---|---|
| SafeAsyncWork | — | 双重检测：`IsAlive` + `engineId_` 匹配（native_safe_async_work.cpp:166-179） | env 销毁后防崩溃 |
| env 销毁处理 | — | 主 env `Deinit()`→`uv_run` 让 TSFN 自行释放；context env 若 `HasActiveTsfn()` 则 **HILOG_FATAL**（ark_native_engine.cpp:710-735） | 销毁前必须释放 TSFN |
| TSFN 队列 | 自有队列 | `std::deque<void*>`+`std::mutex`（非 lock-free）（native_safe_async_work.h:109-111） | mutex 保护 |
| 任务取消 | uv_cancel | 一致：取消后 complete 仍执行，status=napi_cancelled（native_async_work.cpp:198-208） | complete 始终执行 |
| AsyncHook | async_hooks | 框架在但全部 `Emit*` 为**空 stub**（native_callback_scope_manager.h:26-36） | 功能未实现 |
| 追踪 ID | asyncId | `NewAsyncId()` 固定返回 0（native_engine.h:572-575） | 无实际追踪 |
| Worker 限制 | — | 全局 80(硬编码)/THREAD_WORKER 64(可配)/LIMITED 16(硬编码)/OLD 8(可配)（worker_manager.cpp:25-43） | 有硬上限 |

### 引用管理

| 概念 | Node.js N-API | OpenHarmony NAPI | 影响 |
|---|---|---|---|
| 引用追踪 | — | 侵入式双向链表，仅追踪 `ownership_==RUNTIME`（ark_native_reference.cpp:87-92） | USER-owned 不追踪 |
| Finalizer 时序 | 同步 | 批量：非主线程由 `ArkNativeEngine::PostFinalizeTasks` 同步调用 `RunCallbacks`；主线程默认异步，当 pending native binding size 超过 500MB 且当前 `ArkFinalizersPack::GetTotalNativeBindingSize()` 非零时同步调用 `RunCallbacks`；异步 finalizer 由 `RunAsyncCallbacks` 执行。阈值是 `ark_native_engine.h` 中的 `FINALIZERS_PACK_PENDING_NATIVE_BINDING_SIZE_THRESHOLD` | 非立即执行 |
| Sendable 引用 | — | `SendableGlobal<JSValueRef>`，mutex 保护，**无 refCount**（ark_sendable_native_reference.h:34） | 独有类型 |
| Worker 退出清理 | — | Sendable **无自动清理**，必须手动删除（ark_sendable_native_reference.h:30） | 不清理则泄漏 |

### API 表面

| 概念 | Node.js N-API | OpenHarmony NAPI | 影响 |
|---|---|---|---|
| API 版本 | 可变 | `NAPI_VERSION=8`（固定，native_api.h:19） | 与 N-API version 8 对齐 |
| API 废弃 | — | `NAPI_INNER_EXTERN` → `__attribute__((__deprecated__))`，仅 `napi_adjust_external_memory` 使用（native_api.h:30-42） | 调用触发警告 |
| 符号版本 | — | `ace_napi.versionscript` 的启用条件与 global/local 规则见 `docs/knowledge/api-surface.md` | 不是逐符号 allowlist |

### 字符串与定长缓冲区

| 接口形态 | 长度/终止符约定 | 影响 |
|---|---|---|
| `napi_get_value_string_utf8/latin1/utf16`（caller 提供 `buf`，`buf != nullptr && bufsize != 0`） | API 自行写 `buf[copied] = '\0'`；出参长度为不含终止符的字符数 | 缓冲区须按 `length + 1` 分配，比较可直接用 `ASSERT_STREQ`（native_api.cpp:837-842） |
| `napi_get_value_string_*`（`buf == nullptr` 仅探测长度） | 返回**不含** `\0` 的长度（`Utf8Length(vm, true) - 1`） | 不要把探测长度当成已含终止符的缓冲区大小 |
| 「地址 + 长度」类接口：`napi_create_arraybuffer`/`napi_create_sendable_arraybuffer` 的 `data` 出参、`napi_get_arraybuffer_info`/`napi_get_typedarray_info`/`napi_get_dataview_info` 的 `data`、`napi_encode` 返回的 `Uint8Array` backing store | 返回长度即有效范围，缓冲区是 VM 托管 backing store，**没有 null 终止符**，不是调用方可扩展的内存 | 向 `data[length]` 写（包括为凑 `ASSERT_STREQ` 补 `\0`）是越界；`napi_create_arraybuffer` 分配失败时只 `HILOG_WARN`，可能返回 `napi_ok` 而 `data == nullptr`（native_api.cpp:2936-2938），写入前必须判空 |
| `napi_create_typedarray` / `napi_create_sendable_typedarray`（`length` 参数为**元素个数**，native_api.cpp:3230-3254、sample/native_module_typedarray_suite） | 视图有效字节范围 = `byte_offset` 起 `length × sizeof(T)`，须落在父 arraybuffer 内；napi 层无显式 IsHole 检查（对比 `napi_create_dataview` native_api.cpp:3366-3373），越界依赖 JSI 抛 RangeError 经 `GET_RETURN_STATUS` 转成 `napi_pending_exception` | 与 `napi_get_typedarray_info` 出参（字节长度，native_api.cpp:3312）单位不一致：size-1 类型恰好相等，故现有 UT 未暴露差异；把 get_info 的字节长度当元素个数索引 `T*` 会越界数倍；出参仅在 `napi_ok` 时可用 |
| `napi_create_external_arraybuffer` | 内存由 caller 自备，引擎只按 `byte_length` 关联 | 边界责任在调用方；必须提供 `finalize_cb` 释放（native_api.cpp:2968-2993） |

### 错误处理

| 概念 | Node.js N-API | OpenHarmony NAPI | 影响 |
|---|---|---|---|
| 错误码范围 | 0-21 | 0-21 + 3 个 Ark 专有值(22-24)（js_native_api_types.h:73-99） | 不要假设最大 21 |
| 错误结构 | `napi_extended_error_info`(`napi_status`) | `NativeErrorExtendedInfo`(`int errorCode`)（native_engine.h:53-58） | 类型不同 |
| last_error 存储 | engine 局部 | **env 局部**（`NativeEngine::lastError_`，native_engine.h:707），非 thread_local | 容易误判 |
| throw 与 last_error | throw 后 set | throw 调用 `napi_clear_last_error`（**清零**）（native_api.cpp:2683-2774） | 与直觉相反 |
| exception 优先 | — | `NAPI_PREAMBLE` 先检查 `lastException_.IsEmpty()`，短路返回 `napi_pending_exception`（native_api_internal.h:52-64） | exception > status |
| 失败状态与 last_error | 返回非 `napi_ok` 时可查询扩展错误 | `env` 有效的失败路径需通过 `napi_set_last_error` 或配套错误宏返回；直接返回错误码不会更新 `lastError_` | 接口返回值与 `napi_get_last_error_info` 可能不一致 |
| `undefined` 入参 | 非空 JS 值 | `CHECK_ARG` 只检查 handle 是否为 `nullptr`；`undefined` 会继续进入接口的类型校验 | 不能把非空等同于类型合法 |
| 数值提取失败 | 返回类型错误 | `napi_get_value_int32`/`napi_get_value_uint32` 对非 number 返回 `napi_number_expected`，失败路径不写 `result` | 只有返回 `napi_ok` 时出参才可用 |

## 约束规则

- 不要在 execute 回调中调用 napi 函数。原因：子线程，VM 非线程安全。
- 必须 任务完成后 delete_async_work 或关闭 TSFN。原因：未清理泄漏。
- 必须 context env 销毁前释放所有 TSFN。原因：否则 HILOG_FATAL。
- 不要跨 Worker 用普通引用。原因：需 Sendable 变体。
- 必须 Worker 退出前手动删除 Sendable 引用。原因：无自动清理。
- 未经明确人类确认，不要修改公共 API 签名、错误码或生命周期语义；确认和后续检查分别按 `docs/knowledge/api-surface.md` 的 API-01、API-02 执行。原因：公共 API 是对外契约，代码证据不能替代授权。
- 必须 在 API 变更时检查 `ace_napi.versionscript`，只有全局导出或 local 屏蔽需求变化时才修改。原因：当前 `global: *` 与 local masks 不是逐符号白名单，维护规则见 `docs/knowledge/api-surface.md`。
- 必须 有效 `env` 的失败路径通过 `napi_set_last_error` 或配套宏返回，成功路径清除旧错误；不要直接返回非 `napi_ok`。原因：接口状态必须与 `napi_get_last_error_info` 一致。替换错误宏时还必须保持条件极性。
- 必须 检查每次 NAPI 调用的 `napi_status` 后再使用出参；不要把调用前的哨兵值或旧值当成接口结果。原因：`undefined` 等非空错误类型可能通过指针检查，但类型校验失败时出参保持调用前的值。
- 必须 在 NAPI 实现中对即将作为数组下标、表索引、枚举分派值、长度或偏移量的数据做独立的类型与范围校验，再访问内存。原因：调用方可能忽略前序转换错误，且有符号 `-1` 转为无符号后会成为极大值。
- 必须 比较任何 NAPI「地址 + 长度」类接口给出的定长缓冲区（`napi_encode` 的 `Uint8Array`、`napi_create_arraybuffer`/`napi_create_sendable_arraybuffer` 的 `data`、`napi_get_arraybuffer_info`/`napi_get_typedarray_info`/`napi_get_dataview_info` 的 `data`）时按返回长度用 `std::string_view(ptr, len)` 或 `memcmp` 比较；不要为凑 `ASSERT_STREQ` 向 `data[length]` 写 null 终止符。原因：这些缓冲区是 backing store、长度即有效范围、无 null 终止符，写 `data[length] = 0` 越界并破坏堆；约束对 create 系与 get_info 系一致。`napi_get_value_string_*` 这类 caller 提供缓冲区的接口由 API 在缓冲区内补 `\0`，不在该限制内（但缓冲区要按 `length + 1` 分配）。
- 必须 注意 `napi_get_typedarray_info` 的 `length` 出参是字节长度（`typedArray->ByteLength(vm)`，native_api.cpp:3312），不是 Node 语义的元素个数；`data` 转成 `T*` 后有效元素下标为 `length / sizeof(T) - 1`，直接按元素下标访问 `length` 会在多字节元素类型上越界数倍。
- 必须 区分 `napi_create_typedarray`/`napi_create_sendable_typedarray` 两侧的 `length` 单位：入参是元素个数，`napi_get_typedarray_info` 回读出参是字节长度；创建 typedarray 视图时须自行校验 `byte_offset + length × sizeof(T) ≤` 父 arraybuffer 字节数。原因：napi 层对 typedarray 没有 `napi_create_dataview` 那样的显式 IsHole 范围检查，越界只能依赖 JSI RangeError 转 `napi_pending_exception`，不能把出参当作可信结果继续使用。
- 不要假设 napi_status 最大 21。原因：Ark 专有 22-24。
- 避免 依赖 AsyncHook 和 AsyncId。原因：空 stub / 返回 0。
- 可能执行 JS 的 napi 接口必须入口用 `NAPI_PREAMBLE(env)`、出口用 `GET_RETURN_STATUS(env)`。原因：这些接口内部会触发任意 JS 代码执行（函数调用、getter/setter、Proxy trap、toString/valueOf/Symbol.toPrimitive 强制转换、Symbol.hasInstance 等），不带异常拦截时 pending exception 状态下继续执行 native 逻辑易崩溃。`NAPI_PREAMBLE` 先检查 `lastException_.IsEmpty()` 短路返回 `napi_pending_exception` 并将函数体置于 `TryCatch` 内（native_api_internal.h:52-59）；`GET_RETURN_STATUS` 在出口检查 `HasCaught()`，有异常时经 `napi_set_last_error` 返回 `napi_pending_exception`，禁止带异常返回 `napi_ok`（native_api_internal.h:61-64）。
- 需要异常拦截的典型接口类型：`napi_call_function`、`napi_new_instance`、`napi_get/set_named_property`、`napi_get/set_property`、`napi_delete_property`、`napi_has_property`、`napi_get_property_names`、`napi_instanceof`、对象到字符串的强转类接口，以及一切注册/回调 JS 的新增 API。
- 不触发 JS 的纯数据通路接口仍须 `CHECK_ENV`/`CHECK_ARG` + `napi_clear_last_error`/`napi_set_last_error` 维护，但不强制 TryCatch。原因：即使不执行 JS，接口状态也必须与 `napi_get_last_error_info` 一致。
- scope 类接口（`open/close_handle_scope`、`open/close_escapable_handle_scope`、`open/close_callback_scope`）的配对、防下溢、类型不混用等规则见 `docs/knowledge/engine.md` 约束规则段。

## 历史坑与反模式

- AsyncHook 全部空 stub——不要依赖 async hook 行为。
- `NewAsyncId()` 返回 0——不要用于追踪。
- 取消任务后 complete 仍执行——不要假设 Cancel 后不回调。
- context env 销毁时活跃 TSFN 会 HILOG_FATAL——必须先释放。
- Sendable 引用无自动清理——Worker 退出必须手动删除。
- throw 调用 `napi_clear_last_error`（清零）——throw 后 last_error 为空。
- `NativeErrorExtendedInfo` 用 `int` 而非 `napi_status`——与标准不同。
- `last_error` 是 env-local 非 thread_local——容易误判。
- `undefined` 不会被非空检查拦截；忽略数值提取错误后使用预置的 `-1` 会造成负下标，改为无符号只会将其变为极大值。
- `NapiEncodeTest001` 曾用 `res[srcLength] = 0` 给 `napi_encode` 返回的 TypedArray backing store 补 null 终止符以满足 `ASSERT_STREQ`，越界写 1 字节；已改为按 `srcLength` 用 `std::string_view(res, srcLength)` 比较（commit 0722be24，issue #2265）。
- `NAPI_INNER_EXTERN` 非测试构建触发废弃警告——调用 `napi_adjust_external_memory` 注意。
- `ace_napi.versionscript` 不是逐符号白名单；启用条件与检查、修改规则见 `docs/knowledge/api-surface.md`。
- napi_status 含 3 个 Ark 专有值(22-24)——不要假设最大 21。

## 修改前检查

- [ ] execute 回调中是否完全没有 napi 调用？
- [ ] 异步任务/TSFN 是否有配对 delete/release？
- [ ] context env 销毁前是否释放了所有 TSFN？
- [ ] 跨 Worker 是否用了 Sendable 变体？
- [ ] Sendable 引用是否有手动删除路径？
- [ ] 是否拟修改公共 API 签名、错误码或生命周期语义？如是，是否已按 API-01 取得明确人类确认并按 API-02 检查？
- [ ] 是否已检查 `ace_napi.versionscript`，并且仅在全局导出或 local 屏蔽需求变化时修改？
- [ ] 错误返回与 last_error 是否一致、成功路径是否清除旧错误、错误宏的条件极性是否保持？UT 是否同时断言接口状态和扩展错误？
- [ ] 每个 NAPI 出参是否只在返回 `napi_ok` 后读取，错误路径是否避免使用旧值或哨兵值？
- [ ] 数组下标、枚举、长度和偏移量是否在最终使用点做了类型与范围兜底校验？
- [ ] 比较「地址 + 长度」类接口（encode / create_arraybuffer / get_arraybuffer_info / get_typedarray_info / get_dataview_info）给出的缓冲区时是否按返回长度比较、没有向 backing store 写越界的 null 终止符？typedarray 的 `length` 是否按字节长度而非元素个数使用？`create_arraybuffer` 的 `data` 写入前是否判空？`create_typedarray` 的视图范围（元素个数 × 元素大小 + 偏移）是否校验过且仅在 `napi_ok` 后使用出参？
- [ ] 可能执行 JS 的接口是否入口用了 `NAPI_PREAMBLE`、出口用了 `GET_RETURN_STATUS`？纯数据通路接口是否仍维护了 `CHECK_ENV`/`CHECK_ARG` + last_error？
- [ ] UT/XTS 是否覆盖 `nullptr`、`undefined`、错误类型和越界值，并断言错误码、出参及无副作用？
- [ ] 是否避免依赖 AsyncHook/AsyncId？

## 代码和测试

### 代码锚点

| 关键流程 | 入口路径 |
|---|---|
| NativeAsyncWork | `native_engine/native_async_work.{h,cpp}` |
| NativeSafeAsyncWork | `native_engine/native_safe_async_work.{h,cpp}` |
| WorkerManager | `native_engine/worker_manager.{h,cpp}` |
| AsyncContext/HookContext | `native_engine/native_async_context.h`、`native_async_hook_context.h` |
| NativeReference 抽象 | `native_engine/native_reference.h` |
| ReferenceManager | `reference_manager/native_reference_manager.{h,cpp}` |
| NativeSendable | `native_engine/native_sendable.{h,cpp}` |
| Finalizer 批量处理与同步切换 | `native_engine/impl/ark/ark_native_engine.{h,cpp}`（`ArkNativeEngine::PostFinalizeTasks`、`RunCallbacks`、`RunAsyncCallbacks`、`FINALIZERS_PACK_PENDING_NATIVE_BINDING_SIZE_THRESHOLD`）、`native_engine/impl/ark/ark_finalizers_pack.h`（`ArkFinalizersPack`） |
| 公共 API | `interfaces/kits/napi/native_api.h`、`native_engine/native_api.cpp` |
| 内部 API | `interfaces/inner_api/napi/native_node_api.h`、`native_engine/native_node_api.cpp` |
| 转换宏、last_error 设置与查询 | `native_engine/native_api_internal.h`、`native_engine/native_engine.h`、`native_engine/native_api.cpp` |
| 数值提取与边界校验 | `native_engine/native_api.cpp`（`napi_get_value_int32`、`napi_get_value_uint32` 及使用索引/枚举的接口） |
| 字符串长度探测与写入 / 定长缓冲区比较 | `native_engine/native_api.cpp`（`napi_get_value_string_utf8`、`napi_encode`、`napi_create_arraybuffer`、`napi_create_sendable_arraybuffer`、`napi_create_external_arraybuffer`、`napi_create_typedarray`、`napi_create_sendable_typedarray`、`napi_get_arraybuffer_info`、`napi_get_typedarray_info`、`napi_get_dataview_info`）；typedarray 元素个数入参证据见 `sample/native_module_typedarray_suite/napi_typedarray_suite.cpp`；反例修复见 `test/unittest/test_napi.cpp`（`NapiEncodeTest001`，commit 0722be24） |
| 符号版本 | `ace_napi.versionscript` |
| NativeErrorExtendedInfo | `native_engine/native_engine.h:53-58` |

### 测试锚点

| 测试类型 | 路径/类名 |
|---|---|
| 线程安全 | `test/unittest/test_napi_threadsafe.cpp` |
| Worker 管理 | `test/unittest/test_worker_manager.cpp` |
| 引用追踪 | `test/unittest/test_napi_global_ref_track.cpp` |
| Sendable | `test/unittest/test_sendable_napi.cpp` |
| 基础/扩展 API | `test/unittest/test_napi.cpp` 已接入 `test_ark_unittest_base`，可作为执行验证项；`test/unittest/test_napi_ext.cpp` 仅作未接线源码锚点，不在 `test/unittest/BUILD.gn` 的 target `sources` 中，不是执行验证项，状态只能记为 `not-run` |
| 错误入参与边界值 | `test/unittest/test_napi.cpp`、`test_napi_errorcode.cpp`、`sample/native_module_systemtest/test_napi.cpp` |
| 未接线源码锚点，非验证项 | `test/unittest/test_ark_api_allowlist.cpp`：不在 `test/unittest/BUILD.gn`，且无 `HWTEST_F`、`TEST_F` 或 `TEST` 注册；当前不是可运行验证项，不得列入测试命令或作为通过证据 |
| 错误码、异常与 last_error | `test/unittest/test_napi_errorcode.cpp`、`test_napi_pendingexception.cpp`、`test_napi_critical.cpp` |
| Fuzz | `test/fuzztest/runscriptpath_fuzzer/`、`runscriptbuffer_fuzzer/` |
