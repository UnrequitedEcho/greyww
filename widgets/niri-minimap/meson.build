shared_library(
    'niri_minimap',
    [
        'src/main.cpp',
        'src/State.cpp',
        'src/UI.cpp',
        'src/NiriIPC.cpp'
    ],
    include_directories: include_directories('include'),
    dependencies: [
        dependency('gtk+-3.0', version: '>=3.22.0'),
        dependency('jsoncpp'),
        dependency('giomm-2.4'),
    ],
    name_prefix: '',
    install: true,
    install_dir: join_paths(meson.project_source_root(), 'dist/niri_minimap')
)