#!/usr/bin/env python3
"""gen_wrappers.py — generate C++ wrapper methods for LVGL C functions.

Parses LVGL C headers, finds functions not yet wrapped in the lv C++ library,
and generates .gen.hpp files that can be #include'd inside existing class bodies.

Usage:
    python3 scripts/gen_wrappers.py                  # generate all .gen.hpp files
    python3 scripts/gen_wrappers.py --dry-run         # show what would be generated
    python3 scripts/gen_wrappers.py --report          # coverage report per module
    python3 scripts/gen_wrappers.py --module label    # generate only for one module
    python3 scripts/gen_wrappers.py --list-skipped    # show skipped functions
"""

from __future__ import annotations

import argparse
import bisect
import os
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Optional

# ---------------------------------------------------------------------------
# Paths
# ---------------------------------------------------------------------------
SCRIPT_DIR = Path(__file__).resolve().parent
ROOT = SCRIPT_DIR.parent                         # lv/
LV_WRAPPER = ROOT / "include" / "lv"
# LVGL 9.6 keeps its public headers in include/lvgl; what stays in src is private.
def default_lvgl_headers() -> Path:
    if os.environ.get("LVGL_DIR"):
        # An explicit selection must fail clearly rather than use another LVGL.
        return Path(os.environ["LVGL_DIR"]) / "include" / "lvgl"
    candidates = [ROOT.parent / "lvgl" / "include" / "lvgl",
                   ROOT.parent.parent / "third_party" / "lvgl" / "include" / "lvgl"]
    return next((path for path in candidates if path.is_dir()), candidates[0])


LVGL_SRC = default_lvgl_headers()

# ---------------------------------------------------------------------------
# Configuration: prefix → (class_name, hpp_path_relative_to_LV_WRAPPER, is_mixin)
# ---------------------------------------------------------------------------
# Built manually from the exploration of existing wrappers.
# The key is the C function prefix (without trailing underscore).
# Order matters for disambiguation: longer prefixes first.

PREFIX_MAP: dict[str, tuple[str, str, bool]] = {
    # Widgets
    "lv_animimg":       ("AnimImage",     "widgets/animimage.hpp",     False),
    "lv_arc":           ("Arc",           "widgets/arc.hpp",           False),
    "lv_arclabel":      ("ArcLabel",      "widgets/arclabel.hpp",      False),
    "lv_bar":           ("Bar",           "widgets/bar.hpp",           False),
    "lv_button":        ("Button",        "widgets/button.hpp",        False),
    "lv_buttonmatrix":  ("ButtonMatrix",  "widgets/buttonmatrix.hpp",  False),
    "lv_calendar":      ("Calendar",      "widgets/calendar.hpp",      False),
    "lv_canvas":        ("Canvas",        "widgets/canvas.hpp",        False),
    "lv_chart":         ("Chart",         "widgets/chart.hpp",         False),
    "lv_checkbox":      ("Checkbox",      "widgets/checkbox.hpp",      False),
    "lv_dropdown":      ("Dropdown",      "widgets/dropdown.hpp",      False),
    "lv_file_explorer": ("FileExplorer",  "widgets/file_explorer.hpp", False),
    "lv_image":         ("Image",         "widgets/image.hpp",         False),
    "lv_imagebutton":   ("ImageButton",   "widgets/imagebutton.hpp",   False),
    "lv_ime_pinyin":    ("IMEPinyin",     "widgets/ime_pinyin.hpp",    False),
    "lv_keyboard":      ("Keyboard",      "widgets/keyboard.hpp",      False),
    "lv_label":         ("Label",         "widgets/label.hpp",         False),
    "lv_led":           ("Led",           "widgets/led.hpp",           False),
    "lv_line":          ("Line",          "widgets/line.hpp",          False),
    "lv_list":          ("List",          "widgets/list.hpp",          False),
    "lv_lottie":        ("Lottie",        "widgets/lottie.hpp",        False),
    "lv_menu":          ("Menu",          "widgets/menu.hpp",          False),
    "lv_msgbox":        ("Msgbox",        "widgets/msgbox.hpp",        False),
    "lv_roller":        ("Roller",        "widgets/roller.hpp",        False),
    "lv_scale":         ("Scale",         "widgets/scale.hpp",         False),
    "lv_slider":        ("Slider",        "widgets/slider.hpp",        False),
    "lv_spangroup":     ("Spangroup",     "widgets/span.hpp",          False),
    "lv_spinbox":       ("Spinbox",       "widgets/spinbox.hpp",       False),
    "lv_spinner":       ("Spinner",       "widgets/spinner.hpp",       False),
    "lv_switch":        ("Switch",        "widgets/switch.hpp",        False),
    "lv_table":         ("Table",         "widgets/table.hpp",         False),
    "lv_tabview":       ("Tabview",       "widgets/tabview.hpp",       False),
    "lv_textarea":      ("Textarea",      "widgets/textarea.hpp",      False),
    "lv_3dtexture":     ("Texture3D",     "widgets/texture3d.hpp",     False),
    "lv_tileview":      ("Tileview",      "widgets/tileview.hpp",      False),
    "lv_win":           ("Window",        "widgets/win.hpp",           False),
    # Core — order matters: more specific prefixes first
    "lv_obj_set_style": ("StyleMixin",    "core/style.hpp",            True),
    "lv_obj_get_style": ("StyleMixin",    "core/style.hpp",            True),
    "lv_obj":           ("ObjectMixin",   "core/object.hpp",           True),
    "lv_display":       ("Display",       "core/display.hpp",          False),
    "lv_group":         ("Group",         "core/focus.hpp",            False),
    "lv_anim_timeline": ("AnimTimeline",  "core/anim_timeline.hpp",    False),
    "lv_anim":          ("Anim",          "core/anim.hpp",             False),
    "lv_timer":         ("Timer",         "core/timer.hpp",            False),
    "lv_style":         ("Style",         "core/style.hpp",            False),
    "lv_indev":         ("Indev",         "core/indev.hpp",            False),
    "lv_subject":       ("State",         "core/state.hpp",            False),
    "lv_event_dsc":     ("EventDsc",      "core/event.hpp",            False),
    "lv_event":         ("Event",         "core/event.hpp",            False),
    "lv_area":          ("Area",          "core/area.hpp",             False),
    "lv_matrix":        ("Matrix",        "core/matrix.hpp",           False),
    "lv_font":          ("Font",          "core/font.hpp",             False),
}

# Non-owning handles that get a family's methods too, beside its owning class
# (which keeps its own lifetime rules): prefix -> (class, header, generated
# file, self expression). A function is wrapped for one of them only when its
# own class body calls it, as the owning class's methods are not its methods.
REF_TARGETS: dict[str, tuple[str, str, str, str]] = {
    "lv_timer": ("TimerRef", "core/timer.hpp", "core/timer_ref.gen.hpp", "m_timer"),
    "lv_group": ("GroupRef", "core/focus.hpp", "core/group_ref.gen.hpp", "m_group"),
    "lv_style": ("StyleRef", "core/style.hpp", "core/style_ref.gen.hpp", "m_style"),
}

# Classes for which only their own body counts as wrapping a function (a
# helper elsewhere calling it does not give the class the method).
CLASS_SCOPE = {"EventDsc", "Area", "Matrix"}

# Functions a non-owning handle does not get, though its owning class may: they
# decide when the object is deleted, which is its owner's to say.
REF_SKIP: dict[str, set[str]] = {
    # LVGL deleting a timer after its repeat count would leave an owning
    # lv::Timer (which turns it off) holding a deleted timer.
    "TimerRef": {"lv_timer_set_auto_delete"},
}

# Functions a class does not get from the generator, as they suit only some of
# its objects. State<T> holds one kind of subject per T (an integer, a pointer, a
# color, a float): its typed operations are hand-written, for the kinds they
# fit (previous(), set_min_value()/set_max_value()), and string and group
# subjects are not State's.
CLASS_SKIP: dict[str, tuple[str, ...]] = {
    "State": ("lv_subject_get_float", "lv_subject_set_float", "lv_subject_get_string",
              "lv_subject_set_string", "lv_subject_set_string_buffer_static",
              "lv_subject_get_group_element", "lv_subject_set_group_list_static",
              "lv_subject_get_previous_", "lv_subject_set_min_value_", "lv_subject_set_max_value_"),
}

# Classes holding a pointer to const: functions that change what they point to
# are not their methods.
CONST_SELF = {"Font"}

# The headers whose calls count as wrapping a mixin's functions: the mixin's
# own and those of the classes built on it (a call elsewhere, in a helper or a
# widget, does not make the function a method every object has).
MIXIN_SCOPE: dict[str, list[str]] = {
    "ObjectMixin": ["core/object.hpp", "core/objectref.hpp", "core/event.hpp", "core/style.hpp"],
    "StyleMixin": ["core/object.hpp", "core/objectref.hpp", "core/event.hpp", "core/style.hpp"],
}

# Public APIs that are functions rather than methods. In particular, a class
# factory takes a class descriptor, not an existing object's `this` pointer.
NAMESPACE_MAP = {
    "lv_obj_class": ("lv::obj_class", "core/obj_class.gen.hpp"),
    "lv_draw": ("lv::draw", "draw/api.gen.hpp"),
}

# Generated files of classes that share a header with another class, which
# would otherwise both be named after the header (event.gen.hpp).
GEN_FILE: dict[str, str] = {
    "EventDsc": "core/event_dsc.gen.hpp",
}

# Sort by prefix length descending so longer prefixes match first
_SORTED_PREFIXES = sorted(PREFIX_MAP.keys(), key=len, reverse=True)

# Self-expression overrides for classes that don't use m_obj.
# Key = class_name, Value = C++ expression for the self pointer/reference.
SELF_EXPR: dict[str, str] = {
    "Style":         "&m_style",
    "Anim":          "&m_anim",
    "Display":       "m_display",
    "AnimTimeline":  "m_timeline",
    "Group":         "m_group",
    "Timer":         "m_timer",
    "Indev":         "m_indev",
    "State":         "&m_subject",
    "Event":         "m_event",
    "EventDsc":      "m_dsc",
    "Area":          "&m_area",
    "Matrix":        "&m_matrix",
    "Font":          "m_font",
    "TimerRef":      "m_timer",
    "GroupRef":      "m_group",
    "StyleRef":      "m_style",
}

# C++ reserved keywords that can't be used as method names
_CPP_KEYWORDS = {
    "delete", "new", "class", "struct", "template", "typename",
    "virtual", "override", "final", "operator", "throw", "try",
    "catch", "namespace", "using", "return", "break", "continue",
    "switch", "case", "default", "goto", "if", "else", "for",
    "while", "do", "sizeof", "alignof", "static_cast", "const_cast",
    "dynamic_cast", "reinterpret_cast", "true", "false", "nullptr",
    "this", "auto", "register", "volatile", "mutable", "explicit",
    "export", "extern", "friend", "inline", "constexpr", "consteval",
    "constinit", "decltype", "noexcept", "static_assert", "typedef",
    "concept", "requires", "co_await", "co_return", "co_yield",
}

# ---------------------------------------------------------------------------
# Data structures
# ---------------------------------------------------------------------------
@dataclass
class Param:
    type: str
    name: str

    def decl(self) -> str:
        """C++ parameter declaration."""
        if "(*)" in self.type:
            return self.type.replace("(*)", f"(*{self.name})", 1)
        if "[" in self.type:
            base, suffix = self.type.split("[", 1)
            return f"{base.strip()} {self.name}[{suffix}"
        return f"{self.type} {self.name}"


@dataclass
class CFunction:
    """Parsed C function declaration."""
    return_type: str
    name: str
    params: list[Param]
    is_const: bool = False      # first param is const lv_obj_t*
    source_file: str = ""
    deprecated: bool = False    # declared LV_DEPRECATED: LVGL removes it in v10
    guards: tuple[str, ...] = ()
    attributes: tuple[str, ...] = ()

    @property
    def extra_params(self) -> list[Param]:
        """Parameters after the first (self) parameter."""
        return self.params[1:] if self.params else []


@dataclass
class GeneratedMethod:
    """A C++ method to be generated."""
    cpp_name: str
    c_func: str
    return_type: str
    params: list[Param]         # without self
    is_getter: bool
    is_const: bool
    class_name: str
    is_mixin: bool
    guards: tuple[str, ...] = ()
    attributes: tuple[str, ...] = ()


@dataclass
class ModuleInfo:
    """Collection of methods for a single C++ class."""
    class_name: str
    hpp_path: str
    is_mixin: bool
    methods: list[GeneratedMethod] = field(default_factory=list)
    total_c_funcs: int = 0
    already_wrapped: int = 0
    skipped: int = 0
    namespace: str = ""
    functions: list[CFunction] = field(default_factory=list)


# ---------------------------------------------------------------------------
# Overrides (loaded from gen_overrides.yaml if available, or inline defaults)
# ---------------------------------------------------------------------------
DEFAULT_SKIP = {"_lv_"}  # private names, not public declarations

DEFAULT_RENAME: dict[str, str] = {}


def load_overrides() -> tuple[set[str], dict[str, str]]:
    """Load skip/rename from gen_overrides.yaml if it exists."""
    overrides_path = SCRIPT_DIR / "gen_overrides.yaml"
    skip = set(DEFAULT_SKIP)
    rename = dict(DEFAULT_RENAME)
    if overrides_path.exists():
        try:
            import yaml
            with open(overrides_path) as f:
                data = yaml.safe_load(f) or {}
            skip.update(data.get("skip", []))
            rename.update(data.get("rename", {}))
        except ImportError:
            # Fallback: simple line parser for skip list
            with open(overrides_path) as f:
                content = f.read()
            for m in re.finditer(r"^\s*-\s+(lv_\w+)", content, re.MULTILINE):
                skip.add(m.group(1))
    return skip, rename


# ---------------------------------------------------------------------------
# Step 1: Parse LVGL C headers
# ---------------------------------------------------------------------------
# Regex to match function declarations in LVGL headers.
# Handles multi-line declarations by first joining continuation lines.
# Recognize the start only; balanced scanning below handles callback arguments.
FUNC_DECL_RE = re.compile(
    r"^[ \t]*(?:(?:static\s+inline|LV_ATTRIBUTE_\w+|extern)\s+)*"
    r"([\w*][\w* \t]*?)\s+(lv_\w+)\s*\(", re.MULTILINE)


def closing_paren(text: str, opening: int) -> int:
    depth = 0
    for i in range(opening, len(text)):
        if text[i] == "(":
            depth += 1
        elif text[i] == ")":
            depth -= 1
            if depth == 0:
                return i
    raise ValueError("unclosed parameter list")


def split_params(raw: str) -> list[str]:
    parts, start, depth = [], 0, 0
    for i, ch in enumerate(raw):
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        elif ch == "," and depth == 0:
            parts.append(raw[start:i].strip())
            start = i + 1
    parts.append(raw[start:].strip())
    return parts


def parse_params(raw: str) -> list[Param]:
    if raw.strip() in ("", "void"):
        return []
    params = []
    for part in split_params(raw):
        if part == "...":
            params.append(Param("...", ""))
            continue
        callback = re.search(r"\(\s*\*\s*(\w+)\s*\)", part)
        if callback:
            name = callback.group(1)
            abstract = part[:callback.start()] + "(*)" + part[callback.end():]
            params.append(Param(abstract.strip(), name))
            continue
        array = re.match(r"(.*?)\b(\w+)\s*((?:\[[^]]*\]\s*)+)$", part)
        if array:
            params.append(Param(array[1].strip() + " " + array[3].strip(), array[2]))
            continue
        value = re.match(r"(.+?)[ \t*]+(\w+)$", part, re.DOTALL)
        if not value:
            raise ValueError(f"unsupported parameter declaration: {part}")
        name = value[2]
        params.append(Param(part[:part.rfind(name)].strip(), name))
    return params


def normalize_type(t: str) -> str:
    """Normalize whitespace in a C type string."""
    t = re.sub(r"\s+", " ", t.strip())
    # Normalize "type *" → "type*" for pointer types
    t = re.sub(r"\s*\*\s*", "* ", t).strip()
    if t.endswith("* "):
        t = t.rstrip()
    return t


# LV_DEPRECATED("why") before a declaration: the message, a string that may hold
# parentheses or several strings joined, or a macro naming one.
DEPRECATED_RE = re.compile(r'LV_DEPRECATED\s*\(\s*(?:\w+|(?:"(?:[^"\\]|\\.)*"\s*)+)\)')
DEPRECATED_DECL_RE = re.compile(DEPRECATED_RE.pattern + r"\s*(?:LV_ATTRIBUTE_\w+\s+)*[\w\s\*]+?\b(lv_\w+)\s*\(")


def conditional_ranges(text: str) -> tuple[list[int], list[tuple[str, ...]]]:
    """Conditions at each line, excluding header guards and C++ linkage guards."""
    offsets, guards, stack = [], [], []
    offset = 0
    for line in text.splitlines(keepends=True):
        offsets.append(offset)
        guards.append(tuple(frame[1] for frame in stack if frame[1]))
        offset += len(line)
        directive = re.match(r"\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)", line)
        if not directive:
            continue
        kind, value = directive[1], directive[2].strip()
        if kind in ("if", "ifdef", "ifndef"):
            ignore = value == "__cplusplus" or (kind == "ifndef" and
                      bool(re.fullmatch(r"[A-Z_][A-Z_0-9]*_H_?", value)))
            condition = value if kind == "if" else f"defined({value})"
            if kind == "ifndef":
                condition = "!" + condition
            stack.append(([condition], None if ignore else condition))
        elif kind in ("elif", "else") and stack:
            previous, current = stack[-1]
            condition = "!(" + " || ".join(f"({x})" for x in previous) + ")"
            if kind == "elif":
                condition += f" && ({value})"
                previous.append(value)
            stack[-1] = (previous, condition if current is not None else None)
        elif kind == "endif" and stack:
            stack.pop()
    return offsets, guards


# The LVGL version the committed headers were generated from, which
# check_generated.py compares only against a build of that same version.
GENERATED_FROM = Path(__file__).resolve().parent / "generated_from.txt"


def lvgl_version(lvgl_src: Path) -> str:
    """LVGL's MAJOR.MINOR.PATCH from the lv_version.h at or above `lvgl_src`."""
    for folder in (lvgl_src, *lvgl_src.parents[:3]):
        header = folder / "lv_version.h"
        if header.is_file():
            text = header.read_text(errors="replace")
            parts = [re.search(rf"#define\s+LVGL_VERSION_{p}\s+(\d+)", text) for p in ("MAJOR", "MINOR", "PATCH")]
            if all(parts):
                return ".".join(m.group(1) for m in parts)
    return "unknown"


def parse_headers(lvgl_src: Path) -> list[CFunction]:
    """Parse public declarations, retaining their feature conditions."""
    funcs = []
    for hfile in sorted(lvgl_src.rglob("*.h")):
        # LVGL's API maps keep old names working for old code: not its API.
        if "api_map" in hfile.parts or hfile.name.startswith("lv_api_map"):
            continue
        text = hfile.read_text(errors="replace")
        deprecated = {m.group(1) for m in DEPRECATED_DECL_RE.finditer(text)}
        text = DEPRECATED_RE.sub("", text)
        text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), text, flags=re.DOTALL)
        text = re.sub(r"//[^\n]*", "", text)
        text = re.sub(r"\\\n", " ", text)
        offsets, guards = conditional_ranges(text)
        # Keep offsets stable while removing directives from declaration matching.
        cleaned = re.sub(r"^[ \t]*#[^\n]*", lambda m: " " * len(m[0]), text, flags=re.MULTILINE)
        for match in FUNC_DECL_RE.finditer(cleaned):
            if match[1].strip() in {"return", "else", "case"}:
                continue
            opening = match.end() - 1
            try:
                end = closing_paren(cleaned, opening)
                suffix = cleaned[end + 1:].lstrip()
                if suffix.startswith("LV_FORMAT_ATTRIBUTE"):
                    attr = suffix.index("(")
                    suffix = suffix[closing_paren(suffix, attr) + 1:].lstrip()
                if not suffix.startswith((";", "{")):
                    continue
                params = parse_params(cleaned[opening + 1:end])
            except ValueError as error:
                raise ValueError(f"{hfile}: {match[2]}: {error}") from error
            funcs.append(CFunction(
                return_type=normalize_type(match[1]), name=match[2], params=params,
                is_const=bool(params and re.match(r"^const\b", params[0].type)),
                source_file=str(hfile.relative_to(lvgl_src)), deprecated=match[2] in deprecated,
                guards=guards[bisect.bisect_right(offsets, match.start()) - 1],
                attributes=tuple(re.findall(r"\bLV_ATTRIBUTE_\w+\b", match[0]))))
    return funcs


# ---------------------------------------------------------------------------
# Step 2: Scan existing wrappers for already-referenced C functions
# ---------------------------------------------------------------------------
def scan_wrapped_functions(lv_wrapper: Path, include_generated: bool = False) -> set[str]:
    """Find C calls in wrapper code, excluding generated headers unless requested."""
    wrapped = set()
    ref_re = re.compile(r"\blv_[a-z0-9][a-z0-9_]*(?=\s*\()")
    for hpp in lv_wrapper.rglob("*.hpp"):
        if hpp.name.endswith(".gen.hpp") and not include_generated:
            continue
        text = hpp.read_text(errors="replace")
        text = re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.DOTALL)
        wrapped.update(ref_re.findall(text))
    return wrapped


def calls_in(text: str) -> set[str]:
    """The lv_ C calls in `text`, comments skipped."""
    text = re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.DOTALL)
    return set(re.findall(r"\blv_[a-z0-9][a-z0-9_]*(?=\s*\()", text))


def class_body(text: str, class_name: str) -> str:
    """The body of `class class_name {...}` (or struct) in text, '' if none."""
    m = re.search(rf"\b(?:class|struct)\s+{re.escape(class_name)}\b[^;{{]*\{{", text)
    if not m:
        return ""
    depth, i = 1, m.end()
    while i < len(text) and depth:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        i += 1
    return text[m.end():i - 1]


def scan_class_calls(lv_wrapper: Path, hpp_path: str, class_name: str) -> set[str]:
    """C calls a hand-written class body makes (its generated include excluded)."""
    path = lv_wrapper / hpp_path
    return calls_in(class_body(path.read_text(errors="replace"), class_name)) if path.exists() else set()


def scan_files_calls(lv_wrapper: Path, hpp_paths: list[str]) -> set[str]:
    """C calls the hand-written headers `hpp_paths` make."""
    found = set()
    for hpp in hpp_paths:
        path = lv_wrapper / hpp
        if path.exists():
            found |= calls_in(path.read_text(errors="replace"))
    return found


def scan_cpp_method_names(lv_wrapper: Path, hpp_path: str) -> set[str]:
    """Scan a specific .hpp file for C++ method names (hand-written).

    Used to detect name conflicts between mixin classes sharing inheritance.
    """
    names = set()
    full_path = lv_wrapper / hpp_path
    if not full_path.exists():
        return names
    text = full_path.read_text(errors="replace")
    # Match method declarations: return_type name(params)
    # Captures the method name from patterns like:
    #   Derived& name(
    #   void name(
    #   [[nodiscard]] int32_t name(
    method_re = re.compile(r"(?:^|\s)(\w+)\s*\([^)]*\)\s*(?:const\s*)?noexcept", re.MULTILINE)
    for m in method_re.finditer(text):
        name = m.group(1)
        # Skip keywords and types
        if name not in ("if", "for", "while", "return", "noexcept", "static",
                        "template", "class", "struct", "void", "bool", "int",
                        "auto", "constexpr", "inline", "explicit", "virtual"):
            names.add(name)
    return names


# ---------------------------------------------------------------------------
# Step 3: Map C functions to C++ classes
# ---------------------------------------------------------------------------
def find_prefix(fname: str) -> Optional[str]:
    """Find the longest matching prefix for a C function name."""
    for prefix in _SORTED_PREFIXES:
        if fname.startswith(prefix + "_") or fname == prefix:
            return prefix
    return None


def cpp_method_name(fname: str, prefix: str, rename_map: dict[str, str]) -> Optional[str]:
    """Derive the C++ method name from a C function name.

    Returns None if the name is a C++ reserved keyword.
    """
    if fname in rename_map:
        return rename_map[fname]
    # Strip prefix + underscore
    suffix = fname[len(prefix) + 1:]
    if suffix in _CPP_KEYWORDS:
        return None
    return suffix


def classify_method(func: CFunction, prefix: str, class_name: str,
                    is_mixin: bool, name: str) -> GeneratedMethod:
    """Classify a C function and create a GeneratedMethod."""
    is_getter = (
        func.is_const
        or name.startswith("get_")
        or name.startswith("is_")
        or name.startswith("has_")
    )
    # Const methods make embedded C structs const, unlike pointer-backed handles.
    # A getter name alone does not permit passing such storage to a mutable C API.
    owns_self = SELF_EXPR.get(class_name, "").startswith("&")
    return GeneratedMethod(
        cpp_name=name,
        c_func=func.name,
        return_type=func.return_type,
        params=func.extra_params,
        is_getter=is_getter,
        is_const=func.is_const or (is_getter and not owns_self),
        class_name=class_name,
        is_mixin=is_mixin,
        guards=func.guards,
        attributes=func.attributes,
    )


# ---------------------------------------------------------------------------
# Step 4: Generate C++ code
# ---------------------------------------------------------------------------
def gen_method_code(m: GeneratedMethod) -> str:
    """Generate C++ method code for a single method."""
    # Parameter declarations (without self)
    param_decls = ", ".join(p.decl() for p in m.params)
    # Parameter forwards (just names)
    param_names = ", ".join(p.name for p in m.params)

    # Self accessor
    if m.is_mixin:
        self_expr = "obj()"
    elif m.class_name in SELF_EXPR:
        self_expr = SELF_EXPR[m.class_name]
    else:
        self_expr = "m_obj"

    # Call expression
    args = self_expr
    if param_names:
        args += ", " + param_names
    call = f"{m.c_func}({args})"

    const = " const" if m.is_const else ""
    attribute = (" ".join(m.attributes) + " ") if m.attributes else ""

    if m.return_type != "void":
        # Non-void return — mark getters as [[nodiscard]]
        nodiscard = "[[nodiscard]] " if m.is_getter else ""
        return (
            f"{attribute}{nodiscard}{m.return_type} {m.cpp_name}({param_decls}){const} noexcept {{\n"
            f"    return {call};\n"
            f"}}\n"
        )
    elif m.is_const:
        # Void const method (e.g., get_letter_pos — output via pointer param)
        return (
            f"{attribute}void {m.cpp_name}({param_decls}){const} noexcept {{\n"
            f"    {call};\n"
            f"}}\n"
        )
    else:
        # Fluent setter/action
        if m.is_mixin:
            ret_type = "Derived&"
            ret_expr = "*static_cast<Derived*>(this)"
        else:
            ret_type = f"{m.class_name}&"
            ret_expr = "*this"
        return (
            f"{attribute}{ret_type} {m.cpp_name}({param_decls}) noexcept {{\n"
            f"    {call};\n"
            f"    return {ret_expr};\n"
            f"}}\n"
        )


def guarded(code: str, guards: tuple[str, ...]) -> str:
    if not guards:
        return code
    return "#if " + " && ".join(f"({g})" for g in guards) + "\n" + code + "#endif\n"


def gen_namespace_content(module: ModuleInfo) -> str:
    lines = ["// Auto-generated by gen_wrappers.py — do not edit\n#pragma once\n",
             "#include <lv/core/lvgl.hpp>\n", f"namespace {module.namespace} {{\n"]
    for source, guards in sorted({(f.source_file, f.guards) for f in module.functions}):
        if source:
            # Include the declaration even when the LVGL umbrella omits a backend.
            # Installed/desktop LVGL exposes include/, while ESP-IDF exposes
            # its source root. Both paths name the same public 9.6 header.
            include = (f"#if __has_include(<lvgl/{source}>)\n"
                       f"#include <lvgl/{source}>\n"
                       "#else\n"
                       f"#include <include/lvgl/{source}>\n"
                       "#endif\n")
            lines.insert(-1, guarded(include, guards))
    prefix = next(k for k, v in NAMESPACE_MAP.items() if v[0] == module.namespace)
    for f in sorted(module.functions, key=lambda f: f.name):
        name = f.name[len(prefix) + 1:]
        params = ", ".join(p.decl() for p in f.params)
        args = ", ".join(p.name for p in f.params)
        call = f"::{f.name}({args})"
        statement = call if f.return_type == "void" else "return " + call
        attribute = (" ".join(f.attributes) + " ") if f.attributes else ""
        code = f"inline {attribute}{f.return_type} {name}({params}) noexcept {{\n    {statement};\n}}\n"
        lines.append(guarded(code, f.guards))
    lines.append(f"}} // namespace {module.namespace}\n")
    return "".join(lines)


def gen_file_content(module: ModuleInfo) -> str:
    """Generate complete .gen.hpp file content."""
    lines = [
        f"// Auto-generated by gen_wrappers.py — do not edit\n",
        f"// Missing {module.class_name} wrappers for LVGL C functions\n",
        f"\n",
    ]
    for method in sorted(module.methods, key=lambda m: m.cpp_name):
        lines.append(guarded(gen_method_code(method), method.guards))
        lines.append("\n")
    return "".join(lines)


# ---------------------------------------------------------------------------
# Step 5: Determine output paths
# ---------------------------------------------------------------------------
def gen_hpp_path(hpp_path: str, class_name: str, is_mixin: bool) -> Path:
    """Compute the .gen.hpp output path from the wrapper .hpp path.

    Uses _mixin suffix to disambiguate when a mixin shares an .hpp with
    a concrete class (e.g., StyleMixin vs Style in core/style.hpp).
    """
    p = Path(hpp_path)
    stem = p.stem  # e.g., "style"
    if is_mixin:
        return p.parent / f"{stem}_mixin.gen.hpp"
    return p.parent / f"{stem}.gen.hpp"


def should_skip_func(func: CFunction, skip_set: set[str],
                     wrapped: set[str]) -> Optional[str]:
    """Return skip reason or None if function should be wrapped."""
    # Already wrapped in hand-written code
    if func.name in wrapped:
        return "already wrapped"

    # LVGL removes it in v10: wrap its replacement instead
    if func.deprecated:
        return "deprecated"

    # Explicit skip list
    if func.name in skip_set:
        return "in skip list"
    for pattern in skip_set:
        if pattern in func.name:
            return f"matches skip pattern '{pattern}'"

    # Internal functions
    if func.name.startswith("_lv_"):
        return "internal (_lv_)"

    # Factories need an ownership-aware wrapper, not a method on an instance.
    if func.name.endswith("_create"):
        return "factory (_create): needs an ownership-aware wrapper"
    if any(p.type == "..." for p in func.params):
        return "variadic: needs a forwarding wrapper"

    # Functions with no parameters (global utils, not methods)
    if not func.params:
        return "no parameters (not a method)"

    # First param must match the expected self type for this prefix
    prefix = find_prefix(func.name)
    if not prefix:
        return "no matching prefix"

    first = func.params[0].type
    expected_types = _expected_self_types(prefix)
    if not any(is_self_param(first, et) for et in expected_types):
        return f"first param '{first}' not expected self type"

    return None


def is_self_param(c_type: str, self_type: str) -> bool:
    """Whether a first parameter of c_type takes the object a method is called on.

    Only one pointer to self_type, const or not: `lv_obj_t **` names a pointer
    the caller keeps, which a method has no place for.
    """
    return re.fullmatch(rf"(?:const\s+)?{re.escape(self_type)}\s*\*", c_type.strip()) is not None


def _expected_self_types(prefix: str) -> list[str]:
    """Return expected self-parameter types for a given prefix."""
    type_map = {
        "lv_obj": ["lv_obj_t"],
        "lv_obj_set_style": ["lv_obj_t"],
        "lv_obj_get_style": ["lv_obj_t"],
        "lv_display": ["lv_display_t"],
        "lv_group": ["lv_group_t"],
        "lv_anim": ["lv_anim_t"],
        "lv_anim_timeline": ["lv_anim_timeline_t"],
        "lv_timer": ["lv_timer_t"],
        "lv_style": ["lv_style_t"],
        "lv_indev": ["lv_indev_t"],
        "lv_subject": ["lv_subject_t"],
        "lv_event": ["lv_event_t"],
        "lv_event_dsc": ["lv_event_dsc_t"],
        "lv_area": ["lv_area_t"],
        "lv_matrix": ["lv_matrix_t"],
        "lv_font": ["lv_font_t"],
    }
    # Widgets all use lv_obj_t
    if prefix not in type_map:
        return ["lv_obj_t"]
    return type_map[prefix]


# ---------------------------------------------------------------------------
# Step 6: Resolve name conflicts between mixin classes
# ---------------------------------------------------------------------------

# Mixin classes that share inheritance in widget classes.
# For each mixin, list the sibling mixin headers whose method names must not collide.
_MIXIN_SIBLINGS: dict[str, list[str]] = {
    "StyleMixin": ["core/object.hpp", "core/event.hpp"],
    "ObjectMixin": ["core/style.hpp", "core/event.hpp"],
}


def _resolve_mixin_conflicts(modules: dict[str, ModuleInfo],
                             lv_wrapper: Path) -> None:
    """Rename generated methods that conflict with sibling mixin methods.

    When StyleMixin generates a method named 'x' but ObjectMixin already has 'x',
    rename the StyleMixin method to 'style_x' to avoid ambiguity in derived classes.
    """
    for key, mod in modules.items():
        if mod.class_name not in _MIXIN_SIBLINGS:
            continue

        # Collect all method names from sibling mixin headers
        sibling_names: set[str] = set()
        for sibling_hpp in _MIXIN_SIBLINGS[mod.class_name]:
            sibling_names.update(scan_cpp_method_names(lv_wrapper, sibling_hpp))

        # Also collect names from sibling .gen.hpp files (already generated)
        for sib_key, sib_mod in modules.items():
            if sib_key == key:
                continue
            # Only mixins widgets also inherit can collide (not Event, say).
            if sib_mod.is_mixin and sib_mod.hpp_path in _MIXIN_SIBLINGS.get(mod.class_name, []):
                for m in sib_mod.methods:
                    sibling_names.add(m.cpp_name)

        # Rename conflicting methods
        prefix_map = {
            "StyleMixin": "style_",
            "ObjectMixin": "obj_",
        }
        prefix = prefix_map.get(mod.class_name, "")
        for method in mod.methods:
            if method.cpp_name in sibling_names:
                method.cpp_name = prefix + method.cpp_name


# ---------------------------------------------------------------------------
# Main pipeline
# ---------------------------------------------------------------------------
def dedupe_methods(methods: list[GeneratedMethod]) -> list[GeneratedMethod]:
    """Drop methods with the C++ name and parameter types of an earlier one.

    A getter and a setter may share a name (a style property's
    lv_obj_get_style_<x>(part) and lv_obj_set_style_<x>(value, selector)):
    they overload each other, and both are kept."""
    seen: set[tuple[str, tuple[str, ...]]] = set()
    unique = []
    for m in methods:
        key = (m.cpp_name, tuple(p.type for p in m.params))
        if key not in seen:
            seen.add(key)
            unique.append(m)
    return unique


def run(args: argparse.Namespace) -> int:
    lvgl_src = args.lvgl_src
    if not lvgl_src.is_dir():
        print(f"error: LVGL source not found at {lvgl_src}", file=sys.stderr)
        return 2
    if not LV_WRAPPER.is_dir():
        print(f"error: lv wrapper not found at {LV_WRAPPER}", file=sys.stderr)
        return 2

    skip_set, rename_map = load_overrides()

    # Parse all LVGL C headers
    all_funcs = parse_headers(lvgl_src)
    print(f"Parsed {len(all_funcs)} function declarations from LVGL headers")

    # Scan existing wrappers
    wrapped = scan_wrapped_functions(LV_WRAPPER)
    print(f"Found {len(wrapped)} C functions already referenced in lv wrappers")

    # Classify functions into modules
    modules: dict[str, ModuleInfo] = {}
    skipped_funcs: list[tuple[str, str]] = []

    for func in all_funcs:
        namespace_prefix = next((p for p in sorted(NAMESPACE_MAP, key=len, reverse=True)
                                 if func.name.startswith(p + "_")), None)
        if namespace_prefix:
            namespace, path = NAMESPACE_MAP[namespace_prefix]
            if args.module and args.module.lower() != namespace.split("::")[-1]:
                continue
            key = namespace
            mod = modules.setdefault(key, ModuleInfo(namespace, path, False, namespace=namespace))
            mod.total_c_funcs += 1
            reason = None
            if func.name in wrapped:
                mod.already_wrapped += 1
                reason = "already wrapped"
            elif func.deprecated:
                reason = "deprecated"
            elif any(p.type == "..." for p in func.params):
                reason = "variadic: needs a forwarding wrapper"
            elif func.name in skip_set:
                reason = "in skip list"
            if reason:
                if reason != "already wrapped":
                    mod.skipped += 1
                skipped_funcs.append((func.name, reason))
            else:
                mod.functions.append(func)
            continue
        prefix = find_prefix(func.name)
        if prefix is None:
            if args.module:
                continue
            mod = modules.setdefault("unmapped", ModuleInfo("Unmapped families", "", False))
            mod.total_c_funcs += 1
            reason = "already wrapped" if func.name in wrapped else "no configured family"
            if reason == "already wrapped":
                mod.already_wrapped += 1
            else:
                mod.skipped += 1
            skipped_funcs.append((func.name, reason))
            continue

        class_name, hpp_path, is_mixin = PREFIX_MAP[prefix]

        # Filter by --module if specified
        if args.module and class_name.lower() != args.module.lower():
            continue

        # Initialize module
        key = f"{class_name}:{hpp_path}"
        if key not in modules:
            modules[key] = ModuleInfo(
                class_name=class_name,
                hpp_path=hpp_path,
                is_mixin=is_mixin,
            )
        mod = modules[key]
        mod.total_c_funcs += 1

        # Check if should skip
        if class_name in MIXIN_SCOPE:
            family_wrapped = scan_files_calls(LV_WRAPPER, MIXIN_SCOPE[class_name])
        elif class_name in CLASS_SCOPE:
            family_wrapped = scan_class_calls(LV_WRAPPER, hpp_path, class_name)
        else:
            family_wrapped = wrapped
        reason = should_skip_func(func, skip_set, family_wrapped)
        if not reason and any(func.name.startswith(n) for n in CLASS_SKIP.get(class_name, ())):
            reason = f"suits only some {class_name} objects: hand-written where it fits"
        if not reason and class_name in CONST_SELF and not func.params[0].type.strip().startswith("const"):
            reason = f"changes the {class_name.lower()}: {class_name} holds a pointer to const"
        if reason:
            if reason == "already wrapped":
                mod.already_wrapped += 1
            else:
                mod.skipped += 1
            skipped_funcs.append((func.name, reason))
            continue

        # Derive C++ name — skip if it's a reserved keyword
        name = cpp_method_name(func.name, prefix, rename_map)
        if name is None:
            mod.skipped += 1
            skipped_funcs.append((func.name, "C++ reserved keyword"))
            continue

        # Classify and add
        method = classify_method(func, prefix, class_name, is_mixin, name)
        mod.methods.append(method)

    # The same families' methods on their non-owning handles.
    for func in all_funcs:
        prefix = find_prefix(func.name)
        if prefix not in REF_TARGETS:
            continue
        class_name, hpp_path, _gen, _self = REF_TARGETS[prefix]
        if args.module and class_name.lower() != args.module.lower():
            continue
        key = f"{class_name}:{hpp_path}"
        mod = modules.setdefault(key, ModuleInfo(class_name=class_name, hpp_path=hpp_path, is_mixin=False))
        mod.total_c_funcs += 1
        reason = should_skip_func(func, skip_set, scan_class_calls(LV_WRAPPER, hpp_path, class_name))
        if not reason and func.name in REF_SKIP.get(class_name, set()):
            reason = "decides when its object is deleted: its owner's to say"
        name = None if reason else cpp_method_name(func.name, prefix, rename_map)
        # Style properties are set as lv::Style's hand-written setters are
        # named: style_ref(s).opa(v), as Style().opa(v).
        if name and class_name == "StyleRef" and name.startswith("set_") and name[4:] not in _CPP_KEYWORDS:
            name = name[4:]
        if not reason and name is None:
            reason = "C++ reserved keyword"
        if reason:
            if reason == "already wrapped":
                mod.already_wrapped += 1
            else:
                mod.skipped += 1
            skipped_funcs.append((f"{func.name} [{class_name}]", reason))
            continue
        mod.methods.append(classify_method(func, prefix, class_name, False, name))

    for mod in modules.values():
        mod.methods = dedupe_methods(mod.methods)

    # Resolve name conflicts between mixin classes that share inheritance.
    # Widgets inherit ObjectMixin + StyleMixin + EventMixin, so method names
    # must not collide across these. Scan sibling mixin headers for names.
    _resolve_mixin_conflicts(modules, LV_WRAPPER)

    # --- Report mode ---
    if args.report:
        generated_refs = scan_wrapped_functions(LV_WRAPPER, include_generated=True) - wrapped
        print(f"\n{'CLASS':<25} {'TOTAL':>6} {'MANUAL':>7} {'GENERATED':>9} {'NEW':>5} {'SKIP':>6}")
        totals = [0] * 5
        for key in sorted(modules):
            mod = modules[key]
            candidates = [m.c_func for m in mod.methods] + [f.name for f in mod.functions]
            generated = sum(name in generated_refs for name in candidates)
            row = [mod.total_c_funcs, mod.already_wrapped, generated, len(candidates) - generated, mod.skipped]
            totals = [a + b for a, b in zip(totals, row)]
            print(f"{mod.class_name:<25} {row[0]:>6} {row[1]:>7} {row[2]:>9} {row[3]:>5} {row[4]:>6}")
        print(f"{'TOTAL':<25} {totals[0]:>6} {totals[1]:>7} {totals[2]:>9} {totals[3]:>5} {totals[4]:>6}")
        print("MANUAL/GENERATED are existing wrapper references; NEW are generation candidates.")
        print("SKIP entries are not covered; --list-skipped gives every reason.")
        print("Unmapped families are included above, not silently omitted.")
        return 0

    # --- List skipped mode ---
    if args.list_skipped:
        print(f"\nSkipped functions ({len(skipped_funcs)}):")
        for fname, reason in sorted(skipped_funcs):
            print(f"  {fname:<50} ({reason})")
        return 0

    # --- Generate mode ---
    # Regenerating one module in place from another LVGL version would mix
    # versions in lv's headers, under the version recorded for all of them.
    if (not args.dry_run and args.module and args.output_dir.resolve() == LV_WRAPPER.resolve()
            and GENERATED_FROM.exists()):
        recorded, source = GENERATED_FROM.read_text().strip(), lvgl_version(lvgl_src)
        if source != recorded:
            print(f"error: lv's headers come from LVGL {recorded}, this LVGL is {source}: "
                  "regenerate all of them (no --module), or write elsewhere with --output-dir",
                  file=sys.stderr)
            return 2
    generated_count = 0
    for key in sorted(modules):
        mod = modules[key]
        if not mod.hpp_path:
            continue
        ref_gen = {c: g for c, _h, g, _s in REF_TARGETS.values()} | GEN_FILE
        if mod.namespace:
            relative = Path(mod.hpp_path)
        elif mod.class_name in ref_gen:
            relative = Path(ref_gen[mod.class_name])
        else:
            relative = gen_hpp_path(mod.hpp_path, mod.class_name, mod.is_mixin)
        out_path = args.output_dir / relative
        # A file that wraps nothing any more (everything it wrapped is now
        # deprecated, for instance) is emptied, as its class still includes it.
        if not mod.methods and not mod.functions and not out_path.exists():
            continue
        content = gen_namespace_content(mod) if mod.namespace else gen_file_content(mod)

        if args.dry_run:
            print(f"\n{'='*60}")
            print(f"Would write: {out_path}")
            print(f"  {len(mod.methods) + len(mod.functions)} wrappers for {mod.class_name}")
            print(f"{'='*60}")
            print(content)
        else:
            out_path.parent.mkdir(parents=True, exist_ok=True)
            out_path.write_text(content)
            print(f"Generated {out_path.relative_to(args.output_dir)} "
                  f"({len(mod.methods) + len(mod.functions)} wrappers)")
            generated_count += 1

    if not args.dry_run:
        print(f"\nGenerated {generated_count} .gen.hpp files")
        # Recorded beside the generator when it writes all of lv's own headers
        # (a single --module leaves the others from the version recorded).
        if args.output_dir.resolve() == LV_WRAPPER.resolve() and not args.module:
            GENERATED_FROM.write_text(lvgl_version(lvgl_src) + "\n")
    return 0


def main():
    parser = argparse.ArgumentParser(
        description="Generate C++ wrapper methods for LVGL C functions")
    parser.add_argument("--lvgl-src", type=Path, default=LVGL_SRC,
                        help="LVGL public headers (auto-detects LVGL_DIR, a sibling, or third_party/lvgl)")
    parser.add_argument("--output-dir", type=Path, default=LV_WRAPPER,
                        help="Generated header destination (default: include/lv)")
    parser.add_argument("--dry-run", action="store_true",
                        help="Show what would be generated without writing files")
    parser.add_argument("--report", action="store_true",
                        help="Show coverage report per module")
    parser.add_argument("--module", type=str, default="",
                        help="Generate only for a specific module/class")
    parser.add_argument("--list-skipped", action="store_true",
                        help="List all skipped functions with reasons")
    return run(parser.parse_args())


if __name__ == "__main__":
    sys.exit(main())
