libgui_source = [
  'panels/about_panel.cpp',
  'panels/effects_panel.cpp',
  'panels/log_panel.cpp',
  'panels/settings_panel.cpp',
  'gui_manager.cpp',
]

libgui_library = static_library(
  'gui',
  libgui_source,
  dependencies : [
    glm,
    imgui,
    imguifiledialog,
    magic_enum,
    spdlog,
    version_hpp,
    vma,
  ],
  include_directories : vkShade_include_path
)

libgui = declare_dependency(
  link_with : libgui_library,
)
