#!/usr/bin/env python3
"""Check that the pictures and the views used by the UI's code exist (Avalonia only finds out when a window opens).

  check_assets.py [ROOT]

- [IconFile("X")] on the menu actions: UI/Assets/X.png
- Assets/X.png in the C# and XAML files
- the icon of the debugger window of each processor that isn't the main one of its console:
  DebuggerWindowViewModel builds its name from the CpuType
- the debugger's status panel: each view model that DebuggerWindowViewModel creates has a view in DebuggerWindow.axaml
  (without it, the panel shows the name of the class instead of the registers)
"""
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
ui = root / "UI"
used = {}


def use(name, source):
    used.setdefault(name, source)


for path in sorted(list(ui.rglob("*.cs")) + list(ui.rglob("*.axaml"))):
    if "obj" in path.parts or "bin" in path.parts:
        continue
    text = path.read_text(encoding="utf-8-sig")
    source = path.relative_to(root)
    for name in re.findall(r'\[IconFile\("([^"]+)"\)\]', text):
        use(name + ".png", source)
    for name in re.findall(r'Assets/([A-Za-z0-9_]+\.(?:png|ico))', text):
        use(name, source)

console_types = (ui / "Interop/ConsoleTypeExtensions.cs").read_text(encoding="utf-8-sig")
main_cpus = set(re.findall(r"ConsoleType\.\w+ => CpuType\.(\w+)", console_types))
menu = (ui / "ViewModels/MainMenuViewModel.cs").read_text(encoding="utf-8-sig")
for cpu in re.findall(r"DebuggerWindow\.GetOrOpenWindow\(CpuType\.(\w+)\)", menu):
    if cpu not in main_cpus or cpu == "Gameboy":
        use(cpu + "Debugger.png", "UI/ViewModels/MainMenuViewModel.cs")

missing = {name: source for name, source in used.items() if not (ui / "Assets" / name).exists()}
for name, source in missing.items():
    print(f"FAIL UI/Assets/{name} doesn't exist, used by {source}")
print(f"{len(used) - len(missing)}/{len(used)} pictures found")

debugger = (ui / "Debugger/ViewModels/DebuggerWindowViewModel.cs").read_text(encoding="utf-8-sig")
window = (ui / "Debugger/Windows/DebuggerWindow.axaml").read_text(encoding="utf-8-sig")
templates = dict(re.findall(r'<DataTemplate DataType="\{x:Type sv:(\w+)\}">\s*<sv:(\w+)\s*/>', window))
models = sorted(set(re.findall(r"new (\w+StatusViewModel)\(", debugger)))
without_view = [
    model for model in models
    if model not in templates or not (ui / "Debugger/StatusViews" / (templates[model] + ".axaml")).exists()
]
for model in without_view:
    print(f"FAIL {model} doesn't have a view in DebuggerWindow.axaml")
print(f"{len(models) - len(without_view)}/{len(models)} status panels found")
sys.exit(1 if missing or not used or without_view or not models else 0)
