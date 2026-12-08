"""Every locale must cover the catalog and retain printf arguments."""
import json
import re
from pathlib import Path
rows = [json.loads('['+line.strip()[1:-2]+']') for line in Path('src/i18n_strings.inc').read_text().splitlines() if line.startswith('{')]
formats = re.compile(r'%(?:[-+ #0]*\d*(?:\.\d+)?(?:hh|ll|[hljztL])?[diuoxXfFeEgGaAcspn]|%)')
seen = set()
assert rows
for row in rows:
    assert len(row) == 6, row
    spanish, *translations = row
    assert spanish not in seen, spanish
    seen.add(spanish)
    for translated in translations:
        assert translated.strip(), spanish
        assert formats.findall(spanish) == formats.findall(translated), (spanish, translated)
        assert '\ufffd' not in translated
# Every literal lookup is translated; runtime ROM/cheat names remain unchanged.
for path in Path('src').glob('*.c'):
    for match in re.finditer(r'(?:nps64_tr(?:_language)?|status)\("((?:[^"\\]|\\.)*)"', path.read_text()):
        key = json.loads('"'+match[1]+'"')
        assert key in seen, (path, key)
print(f'PASS: {len(rows)} keys, six complete locales and matching printf arguments')
