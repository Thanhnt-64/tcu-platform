#!/usr/bin/env python3
"""Structural spec inspection; does not validate requirements or PlantUML grammar."""
from pathlib import Path
import re
import sys
root = Path(__file__).resolve().parents[1]
errors = []
links = 0
documents = [root / 'README.md', root / 'AGENTS.md', *sorted((root / 'docs').rglob('*.md'))]
source_readme = root / 'sourceCode/README.md'
if source_readme.exists():
    documents.append(source_readme)
# Check our service documentation, keeping the independently versioned dependency
# sourceCode/binderSocket outside this repository's spec conventions.
documents.extend(sorted((root / 'sourceCode/services').rglob('*.md')))
for path in documents:
    content = path.read_text(encoding='utf-8')
    if '```mermaid' in content:
        errors.append(f'{path.relative_to(root)}: Mermaid forbidden')
    for target in re.findall(r'\]\(([^)]+)\)', content):
        if '://' in target or target.startswith('#') or target.startswith('mailto:'):
            continue
        links += 1
        if not (path.parent / target.split('#')[0]).exists():
            errors.append(f'{path.relative_to(root)}: missing target {target}')
ids = {}
for path in [*sorted((root / 'docs/sys2').glob('*.md')), *sorted((root / 'docs/swe1').glob('*.md'))]:
    prefix = 'SWE' if path.parent.name == 'swe1' else 'SYS'
    # Older SYS/SWE specs define requirements in tables. Readable service
    # specs define them as headings; trace tables use links, not definitions.
    content = path.read_text()
    definitions = re.findall(r'^\|\s*(?:`)?(' + prefix + r'-[A-Z]+-\d+)(?:`)?\s*\|', content, re.M)
    definitions += re.findall(r'^###\s+(' + prefix + r'-[A-Z]+-\d+)\s+[—–-]\s+', content, re.M)
    for ident in definitions:
        if ident in ids:
            errors.append(f'duplicate requirement {ident}: {path.name} and {ids[ident]}')
        ids[ident] = path.name
sources = list((root / 'docs').rglob('*.puml'))
for path in sources:
    content = path.read_text()
    if content.count('@startuml') != 1 or content.count('@enduml') != 1:
        errors.append(f'{path.relative_to(root)}: invalid start/end envelope')
print(f'Checked {links} local links, {len(ids)} requirement IDs, {len(sources)} PlantUML source envelopes')
if errors:
    print('\n'.join(errors))
    sys.exit(1)
print('PASS: structural inspection only; no protocol/hardware/render validation')
