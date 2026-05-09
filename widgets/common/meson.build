common_inc = include_directories('include')
gtk_dep = dependency('gtk+-3.0', version: '>=3.22.0')
json_dep = dependency('jsoncpp')

common_lib = static_library (
    'waybar_widget_common',
    [
        'src/Common.cpp',
    ],
    include_directories: common_inc,
    dependencies: [
        gtk_dep,
        json_dep
    ]
)

common_dep = declare_dependency(
    link_with: common_lib,
    include_directories: common_inc,
    dependencies: [
        gtk_dep,
        json_dep
    ]
)
