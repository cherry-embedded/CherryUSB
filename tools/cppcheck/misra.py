"""Generate linked Cppcheck and MISRA reports from a compilation database."""

import argparse
import json
import os
import re
import shlex
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from collections import Counter, defaultdict
from pathlib import Path
from urllib.parse import quote

ROOT = Path(__file__).resolve().parents[2]


def rule_key(rule):
    return tuple(map(int, rule.split(".")))


def load_rules(path, addon):
    rules = {}
    for item in json.loads(path.read_text(encoding="utf-8"))["rules"]:
        rule = item["rule"]
        if (not re.fullmatch(r"\d+\.\d+", rule) or rule in rules or
                item["category"] not in ("Mandatory", "Required", "Advisory") or
                not item["en"] or not item["zh"] or type(item["enabled"]) is not bool):
            raise ValueError(f"Invalid or duplicate MISRA rule {rule} in {path}")
        rules[rule] = item
    if not rules:
        raise ValueError(f"No rules in {path}")
    # Match the addon's getAddonRules(). Native Cppcheck IDs are kept separate.
    supported = {f"{a}.{b}" for a, b in re.findall(r"def misra_(\d+)_(\d+)\(", addon.read_text())}
    if not supported:
        raise RuntimeError(f"No MISRA rule implementations found in {addon}")
    enabled = {rule for rule in supported & rules.keys() if rules[rule]["enabled"]}
    return rules, enabled, supported - enabled


def scan(work, commands, files, addon, disabled):
    database = json.loads(commands.read_text(encoding="utf-8"))
    entries = [entry for entry in database if
               (Path(entry["directory"]) / entry["file"]).resolve() in files
               and entry["file"].endswith(".c")]
    if not entries:
        raise RuntimeError("No C sources from the selected directories in compile_commands.json")
    project = work / "compile_commands.json"
    project.write_text(json.dumps(entries))
    # CMake omits GCC built-ins. HPM SDK uses __GNUC__ to select the toolchain.
    first = entries[0]
    gcc = (first.get("arguments") or shlex.split(first["command"]))[0]
    major = subprocess.check_output([gcc, "-dumpversion"], cwd=first["directory"], text=True).split(".")[0].strip()
    config = work / "addon.json"
    args = ["--suppress-rules=" + ",".join(sorted(disabled, key=rule_key))] if disabled else []
    config.write_text(json.dumps({"script": str(addon), "args": args}))
    coverage = Path(__file__).resolve().with_name("coverage_files.py")
    # Cppcheck 2.13 gates MISRA diagnostics on the style severity.
    result = subprocess.run([
        "cppcheck", f"--project={project}", f"--cppcheck-build-dir={work}",
        f"--addon={config}", f"--addon={coverage}", "--suppress=misra-config",
        f"-D__GNUC__={major}", "--platform=unix32", "--std=c99",
        "--language=c", "--enable=warning,portability,performance,style", "--quiet", "--xml",
        "--xml-version=2"
    ], cwd=ROOT, stderr=subprocess.PIPE, text=True)
    if result.returncode:
        raise RuntimeError(result.stderr)
    xml = ET.fromstring(result.stderr)
    for error in xml.findall("errors/error"):
        if error.attrib["id"] in ("internalError", "syntaxError", "preprocessorErrorDirective", "unknownMacro"):
            raise RuntimeError(ET.tostring(error, encoding="unicode"))
    covered = set()
    for record in work.glob("*.coverage.json"):
        covered.update((ROOT / name).resolve() for name in json.loads(record.read_text(encoding="utf-8")))
    missing = {Path(e["directory"], e["file"]).resolve() for e in entries} - covered
    if missing:
        raise RuntimeError(f"Missing Cppcheck coverage for {missing}")
    return xml, covered & files


def report(xml, files, covered, rules, enabled, args):
    misra = defaultdict(set)
    native = defaultdict(set)
    log = set()
    for error in xml.findall("errors/error"):
        code = error.attrib["id"]
        loc = error.find("location")
        if loc is None:
            continue
        path = (ROOT / loc.attrib["file"]).resolve()
        if path not in files:
            continue
        line, column = int(loc.attrib["line"]), int(loc.get("column", 0))
        if code.startswith("misra-c2012-"):
            rule = code.removeprefix("misra-c2012-")
            if rule not in enabled:
                continue
            item = rules[rule]
            misra[path].add((line, column, rule, item["category"], item["zh"]))
            message = f"{item['category']}: {item['en']}"
        else:
            if error.attrib["severity"] == "style":
                continue
            message = " ".join(error.attrib["msg"].splitlines())
            native[path].add((line, column, code, error.attrib["severity"], message))
        log.add(f"{os.path.relpath(path, ROOT)}:{line}:{column}: ({error.get('severity')}) {message} [{code}]")

    output = args.output.parent
    (output / "cppcheck.log").write_text("".join(s + "\n" for s in sorted(log)), encoding="utf-8")
    version = xml.find("cppcheck").get("version")
    write_report(version, files, covered, misra, args.dirs, args.output, rules, enabled)
    write_report(version, files, covered, native, args.dirs, output / "cppcheck-report.md")
    return misra


def category_counts(findings):
    return Counter(row[3] for rows in findings.values() for row in rows)


def escape_annotation(text):
    return text.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")


def check_ci(findings):
    counts = category_counts(findings)
    print(f"MISRA C:2012  Mandatory={counts['Mandatory']}  Required={counts['Required']}  Advisory={counts['Advisory']}")

    # Emit errors first so Mandatory findings take priority in the Actions UI.
    for category, level in (("Mandatory", "error"), ("Required", "warning")):
        for path in sorted(findings):
            name = escape_annotation(os.path.relpath(path, ROOT)).replace(":", "%3A").replace(",", "%2C")
            for line, col, rule, group, message in sorted(findings[path]):
                if group != category:
                    continue
                location = f"file={name},line={line}"
                if col > 0:
                    location += f",col={col}"
                print(f"::{level} {location}::MISRA C:2012 Rule {rule} ({category}) {escape_annotation(message)}")
    return 1 if counts["Mandatory"] else 0


def write_report(version, files, covered, findings, dirs, output, rules=None, enabled=None):
    is_misra = rules is not None
    counts = Counter(row[2] for rows in findings.values() for row in rows)
    if is_misra:
        title = "MISRA C:2012 (AMD1 + AMD2)"
        categories = category_counts(findings)
        note = ("| Mandatory | Required | Advisory |\n| ---: | ---: | ---: |\n"
                f"| {categories['Mandatory']} | {categories['Required']} | {categories['Advisory']} |\n\n"
                f"MISRA 插件启用 {len(enabled)} 条规则。中文说明概括规则要求，插件可能只检查其中一部分。"
                "原生诊断见 [Cppcheck 报告](cppcheck-report.md)。")
        columns = "违反的规则 | 分级 | 检查内容"
    else:
        title = "Cppcheck 原生诊断"
        note = "保留同一位置上描述不同的诊断。"
        columns = "诊断 ID | 严重程度 | 问题描述"
    scope = ", ".join(os.path.relpath(folder, ROOT) for folder in dirs)
    base = None
    if os.getenv("GITHUB_ACTIONS") == "true":
        base = f"{os.environ['GITHUB_SERVER_URL']}/{os.environ['GITHUB_REPOSITORY']}/blob/{os.environ['GITHUB_SHA']}"
    lines = [
        f"# CherryUSB {title}", "",
        f"Cppcheck {version} · C99 · unix32 · {scope}", "",
        f"扫描 {sum(p.suffix == '.c' for p in covered)} 个 C 文件和 "
        f"{sum(p.suffix == '.h' for p in covered)} 个头文件，"
        f"在 {len(findings)} 个文件中发现 {sum(counts.values())} 处告警，涉及 {len(counts)} 条规则。", "",
        note + "合并日志见 [cppcheck.log](cppcheck.log)。", "",
        "点击文件名查看告警，点击行号跳转到源码。", "",
        "## 文件索引", "", "| 文件 | 告警数 | 命中规则数 |", "| --- | ---: | ---: |"
    ]
    for index, path in enumerate(sorted(findings), 1):
        rows = findings[path]
        lines.append(f"| [`{os.path.relpath(path, ROOT)}`](#file-{index}) | {len(rows)} | {len({row[2] for row in rows})} |")

    for index, path in enumerate(sorted(findings), 1):
        name = os.path.relpath(path, ROOT)
        url = f"{base}/{quote(name)}" if base else quote(os.path.relpath(path, output.parent))
        source = path.read_text(encoding="utf-8", errors="replace").splitlines()
        lines.extend(["", f'<a id="file-{index}"></a>', "", f"## [`{name}`]({url})", "",
                      f"| 行:列 | 源码 | {columns} |", "| --- | --- | --- | --- | --- |"])
        for line, col, rule, level, message in sorted(findings[path]):
            code = source[line - 1].strip() if 1 <= line <= len(source) else ""
            # Escape table separators, including C logical OR, and quote literal backticks.
            fence = "`" * (1 + max(map(len, re.findall(r"`+", code)), default=0))
            code = code.replace("|", r"\|")
            snippet = f"{fence} {code} {fence}" if code else "（无源码文本）"
            message = message.replace("|", r"\|")
            lines.append(f"| [{line}:{col}]({url}#L{line}) | {snippet} | {rule} | {level} | {message} |")

    if is_misra:
        lines.extend(["", "## 规则汇总", "", "| 规则 | 分级 | 英文原文 | 中文说明 | 插件状态 | 告警数 |",
                      "| --- | --- | --- | --- | --- | ---: |"])
        for rule in sorted(rules, key=lambda r: (-counts[r], rule_key(r))):
            item = rules[rule]
            status = "已启用" if rule in enabled else "无专用检查" if item["enabled"] else "已禁用"
            count = counts[rule] if rule in enabled else "-"
            english = item["en"].replace("|", r"\|")
            lines.append(f"| {rule} | {item['category']} | {english} | {item['zh']} | {status} | {count} |")
    else:
        lines.extend(["", "## 诊断汇总", "", "| 诊断 ID | 告警数 |", "| --- | ---: |"])
        lines.extend(f"| `{code}` | {count} |" for code, count in counts.most_common())
    lines.extend(["", f"## 已扫描且无 {title} 告警的文件", ""])
    lines.extend(f"- `{os.path.relpath(path, ROOT)}`" for path in sorted(covered - findings.keys()))
    lines.extend(["", "## 当前构建未覆盖的文件", ""])
    lines.extend(f"- `{os.path.relpath(path, ROOT)}`" for path in sorted(files - covered))
    output.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(lines[4], output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-c", "--compile-commands", type=Path, required=True, help="Path to compile_commands.json")
    parser.add_argument("-r", "--rules", type=Path, required=True, help="Path to rule.json")
    parser.add_argument("-d", "--dirs", type=Path, nargs="+", required=True, help="Source directories to scan recursively")
    parser.add_argument("-o", "--output", type=Path, required=True, help="MISRA report path. cppcheck-report.md and cppcheck.log are written alongside it.")
    parser.add_argument("--ci", action="store_true",
                        help="Fail on Mandatory violations, warn on Required and keep Advisory in reports only.")
    args = parser.parse_args()
    for path in (args.compile_commands, args.rules):
        if not path.is_file():
            parser.error(f"File not found: {path}")
    for folder in args.dirs:
        if not folder.is_dir():
            parser.error(f"Directory not found: {folder}")
    if args.output.is_dir() or args.output.name in ("cppcheck.log", "cppcheck-report.md"):
        parser.error("Specify a report filename distinct from cppcheck.log and cppcheck-report.md")
    files = {p.resolve() for folder in args.dirs for p in folder.rglob("*.[ch]") if p.is_file()}
    paths = subprocess.check_output(["dpkg", "-L", "cppcheck"], text=True).splitlines()
    addon = next(Path(p) for p in paths if p.endswith("/addons/misra.py"))
    rules, enabled, disabled = load_rules(args.rules, addon)
    args.output = args.output.resolve()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.compile_commands.resolve().parent) as tmp:
        xml, covered = scan(Path(tmp), args.compile_commands, files, addon, disabled)
    findings = report(xml, files, covered, rules, enabled, args)
    return check_ci(findings) if args.ci else 0


if __name__ == "__main__":
    raise SystemExit(main())
