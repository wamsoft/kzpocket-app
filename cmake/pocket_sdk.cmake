# PocketJS の C SDK を用意する (jsengine の cmake/pocket_sdk.cmake を元にしたもの)
#
# 探す順:
#   1. KZAPP_POCKET_SDK_DIR が指す作成済みの SDK
#   2. ビルドフォルダに前回作った SDK (${CMAKE_BINARY_DIR}/pocket-sdk)
#   3. PocketJS のソース (POCKETJS_DIR、 既定 ../pocketjs。 無ければ GitHub の wamsoft/pocketjs の
#      KZAPP_POCKETJS_REV を取る) から `bun tools/pocket.ts sdk build` で作る。 bun と cargo (Rust) が要る
# どれも駄目ならエラーにする (kzpocket-app は PocketJS 無しでは作らない)。
#
# 結果: KZAPP_POCKET_SDK_RESOLVED に SDK のフォルダ (見つからなければ空)

set(KZAPP_POCKET_SDK_RESOLVED "")

function(_kzapp_pocket_triple out)
	if(WIN32)
		if(CMAKE_SIZEOF_VOID_P EQUAL 8)
			set(t "x86_64-pc-windows-msvc")
		endif()
	elseif(APPLE)
		if(CMAKE_OSX_ARCHITECTURES MATCHES "x86_64" OR (NOT CMAKE_OSX_ARCHITECTURES AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "x86_64"))
			set(t "x86_64-apple-darwin")
		else()
			set(t "aarch64-apple-darwin")
		endif()
	elseif(ANDROID)
		if(ANDROID_ABI STREQUAL "arm64-v8a")
			set(t "aarch64-linux-android")
		elseif(ANDROID_ABI STREQUAL "x86_64")
			set(t "x86_64-linux-android")
		endif()
	elseif(UNIX)
		if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
			set(t "aarch64-unknown-linux-gnu")
		else()
			set(t "x86_64-unknown-linux-gnu")
		endif()
	endif()
	set(${out} "${t}" PARENT_SCOPE)
endfunction()

function(_kzapp_pocket_sdk_ok dir out)
	if(dir AND EXISTS "${dir}/sdk-manifest.json" AND EXISTS "${dir}/lib/cmake/Pocket/PocketConfig.cmake")
		set(${out} TRUE PARENT_SCOPE)
	else()
		set(${out} FALSE PARENT_SCOPE)
	endif()
endfunction()

set(_pocket_built "${CMAKE_BINARY_DIR}/pocket-sdk")

_kzapp_pocket_sdk_ok("${KZAPP_POCKET_SDK_DIR}" _ok)
if(_ok)
	set(KZAPP_POCKET_SDK_RESOLVED "${KZAPP_POCKET_SDK_DIR}")
else()
	if(KZAPP_POCKET_SDK_DIR)
		message(WARNING "PocketJS SDK: ${KZAPP_POCKET_SDK_DIR} is not an SDK (sdk-manifest.json missing)")
	endif()
	_kzapp_pocket_sdk_ok("${_pocket_built}" _ok)
	if(_ok)
		set(KZAPP_POCKET_SDK_RESOLVED "${_pocket_built}")
	endif()
endif()

if(NOT KZAPP_POCKET_SDK_RESOLVED)
	_kzapp_pocket_triple(_triple)
	find_program(KZAPP_BUN bun)
	find_program(KZAPP_CARGO cargo HINTS "$ENV{HOME}/.cargo/bin" "$ENV{USERPROFILE}/.cargo/bin")
	if(NOT _triple)
		message(FATAL_ERROR "PocketJS SDK: no SDK target for this platform")
	elseif(NOT KZAPP_BUN OR NOT KZAPP_CARGO)
		message(FATAL_ERROR "PocketJS SDK: bun and cargo (Rust) are needed to build the SDK "
			"(or pass -DKZAPP_POCKET_SDK_DIR=<sdk>)")
	else()
		# PocketJS のソース
		if(EXISTS "${POCKETJS_DIR}/tools/pocket.ts")
			set(_pocket_src "${POCKETJS_DIR}")
		else()
			message(STATUS "PocketJS: ${POCKETJS_DIR} not found, fetching wamsoft/pocketjs@${KZAPP_POCKETJS_REV}")
			kzapp_shallow("${KZAPP_POCKETJS_REV}" _pocket_shallow)
			FetchContent_Declare(pocketjs
				GIT_REPOSITORY https://github.com/wamsoft/pocketjs.git
				GIT_TAG ${KZAPP_POCKETJS_REV}
				GIT_SHALLOW ${_pocket_shallow}
				SOURCE_SUBDIR _no_cmake_)   # 取るだけ (add_subdirectory しない)
			FetchContent_MakeAvailable(pocketjs)
			set(_pocket_src "${pocketjs_SOURCE_DIR}")
		endif()
		if(NOT EXISTS "${_pocket_src}/node_modules")
			message(STATUS "PocketJS: bun install")
			execute_process(COMMAND "${KZAPP_BUN}" install --frozen-lockfile
				WORKING_DIRECTORY "${_pocket_src}" RESULT_VARIABLE _r)
			if(NOT _r EQUAL 0)
				execute_process(COMMAND "${KZAPP_BUN}" install WORKING_DIRECTORY "${_pocket_src}" RESULT_VARIABLE _r)
			endif()
		endif()
		message(STATUS "PocketJS SDK: building ${_triple} from ${_pocket_src} (first time takes a few minutes)")
		# macOS: cargo と cc クレートは MACOSX_DEPLOYMENT_TARGET を見る。渡さないと C の部分がビルドした Mac の版向けになる
		set(_pocket_env "")
		if(APPLE AND CMAKE_OSX_DEPLOYMENT_TARGET)
			set(_pocket_env "${CMAKE_COMMAND}" -E env "MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
		endif()
		execute_process(
			COMMAND ${_pocket_env} "${KZAPP_BUN}" tools/pocket.ts sdk build --triple ${_triple} --out "${_pocket_built}"
			WORKING_DIRECTORY "${_pocket_src}"
			RESULT_VARIABLE _r
			OUTPUT_VARIABLE _out ERROR_VARIABLE _out)
		_kzapp_pocket_sdk_ok("${_pocket_built}" _ok)
		if(_r EQUAL 0 AND _ok)
			set(KZAPP_POCKET_SDK_RESOLVED "${_pocket_built}")
		else()
			message(FATAL_ERROR "PocketJS SDK build failed (${_r})\n${_out}")
			file(REMOVE_RECURSE "${_pocket_built}")
		endif()
	endif()
endif()

if(KZAPP_POCKET_SDK_RESOLVED)
	message(STATUS "PocketJS SDK: ${KZAPP_POCKET_SDK_RESOLVED}")
endif()
