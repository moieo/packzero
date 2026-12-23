-- packzero - zero-allocation MessagePack C library for MCUs and servers.
--
-- Standalone build (static is the default):
--   xmake f --kind=static     # static library
--   xmake f --kind=shared     # shared library
--   xmake
--
-- Subdirectory / git submodule use (from the parent xmake.lua):
--   includes("third_party/packzero")
--
--   target("app")
--       set_kind("binary")
--       add_deps("packzero")
--       add_files("src/main.c")

local is_subproject = os.scriptdir() ~= os.projectdir()

if not is_subproject then
    set_version("1.0.0")
end

add_rules("mode.debug", "mode.release")

target("packzero")
    set_kind("$(kind)")
    add_files("src/packzero.c")
    add_includedirs("include", {public = true})
    set_languages("c89")
    add_cflags("-Wall", "-Wextra", {tools = {"gcc", "clang"}})

    -- Feature macros mirror packzero.h defaults; override any of them with
    -- `xmake f --cflags="-DPACKZERO_ENABLE_FLOAT=0"` for a smaller build.
    add_defines(
        "PACKZERO_ENABLE_FLOAT=1",
        "PACKZERO_ENABLE_FLOAT64=1",
        "PACKZERO_ENABLE_INT64=1",
        "PACKZERO_ENABLE_EXT=1",
        "PACKZERO_ENABLE_TIMESTAMP=1",
        "PACKZERO_ENABLE_ERROR_STRING=0",
        "PACKZERO_USE_LIBC_MEMCPY=1",
        {public = true})

    if not is_subproject then
        add_headerfiles("include/packzero.h")
    end

if not is_subproject then
    target("test_packzero")
        set_kind("binary")
        add_deps("packzero")
        add_files("tests/test_packzero.c")
        add_includedirs("include")
        set_languages("c99")

    target("telemetry_demo")
        set_kind("binary")
        add_deps("packzero")
        add_files("examples/telemetry_demo.c")
        add_includedirs("include")
        set_languages("c99")

    target("simple")
        set_kind("binary")
        add_deps("packzero")
        add_files("examples/simple.c")
        add_includedirs("include")
        set_languages("c99")
end