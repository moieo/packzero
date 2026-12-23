# packzero - zero-allocation MessagePack C library for MCUs and servers.
#
# Standalone build: static and shared library builds are controlled by the
# standard Meson option default_library:
#
#   meson setup build                                   # static (default)
#   meson setup build --default-library=shared          # shared
#   meson setup build --default-library=both            # static + shared
#
# Subproject / git submodule use (from the parent meson.build):
#
#   packzero_sp = subproject('packzero')
#   packzero_dep = packzero_sp.get_variable('packzero_dep')
#
# or:
#
#   packzero_dep = dependency('packzero',
#       fallback: ['packzero', 'packzero_dep'])

project('packzero', 'c',
    version: '1.0.0',
    license: 'MIT',
    meson_version: '>= 0.60.0',
    default_options: ['c_std=c89', 'warning_level=2', 'default_library=static'])

is_subproject = meson.is_subproject()
inc = include_directories('include')

feature_defs = {
    'PACKZERO_ENABLE_FLOAT': get_option('enable_float'),
    'PACKZERO_ENABLE_FLOAT64': get_option('enable_float64'),
    'PACKZERO_ENABLE_INT64': get_option('enable_int64'),
    'PACKZERO_ENABLE_EXT': get_option('enable_ext'),
    'PACKZERO_ENABLE_TIMESTAMP': get_option('enable_timestamp'),
    'PACKZERO_ENABLE_ERROR_STRING': get_option('enable_error_string'),
    'PACKZERO_USE_LIBC_MEMCPY': get_option('use_libc_memcpy'),
}

c_args = []
foreach name, enabled : feature_defs
    c_args += '-D@0@=@1@'.format(name, enabled ? '1' : '0')
endforeach

packzero_lib = library('packzero',
    'src/packzero.c',
    include_directories: inc,
    c_args: c_args,
    install: not is_subproject)

packzero_dep = declare_dependency(
    include_directories: inc,
    link_with: packzero_lib,
    compile_args: c_args)

meson.override_dependency('packzero', packzero_dep)

if not is_subproject
    if get_option('build_tests')
        test('packzero-tests',
            executable('test_packzero', 'tests/test_packzero.c',
                dependencies: packzero_dep,
                c_args: ['-std=c99']))
    endif

    if get_option('build_examples')
        executable('telemetry_demo', 'examples/telemetry_demo.c',
            dependencies: packzero_dep,
            c_args: ['-std=c99'])
        executable('simple', 'examples/simple.c',
            dependencies: packzero_dep,
            c_args: ['-std=c99'])
    endif

    install_headers('include/packzero.h')
endif