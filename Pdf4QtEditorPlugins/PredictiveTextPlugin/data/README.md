# Word lists of the Predictive Text plugin

The files are copied unchanged from Predictive Writer
(https://github.com/lidiriel/predictwriter, `extension/data/`, commit 983513c of
2026-11-11), the LibreOffice extension from which the plugin is ported.

| File | Content |
|---|---|
| `fr_FR.words.tsv` | French word forms: `word<TAB>frequency<TAB>verb bits<TAB>elision bits` |
| `fr_FR.elisions.tsv` | Frequent French elided pairs: `elision<TAB>word<TAB>score`, best first |
| `en_US.words.tsv` | English word forms: `word<TAB>frequency` |

The word lists are sorted by lookup key (lowercase, `’` replaced by `'`). The
bit masks are described in `predictivegrammar.h`. The files have LF line
endings (`.gitattributes`).

## Regenerate

With the tools of Predictive Writer, from the Hunspell dictionaries of
`/usr/share/hunspell` (packages hunspell-fr, hunspell-en-us):

```
python3 tools/build_wordlist.py --lang en_US
python3 tools/build_wordlist.py --lang fr_FR \
    --freq sources/frequencywords/fr_full.txt \
    --elision-model <n-gram model of French Wikipedia>.sqlite
```

Then copy the files of `extension/data/` here, and update the commit above.

## Licences

See `3rdparty_licenses/wordlists_notice.txt`:

- French word forms and grammar tags: Hunspell dictionary "Dictionnaires
  Français Dicollecte" (Grammalecte), MPL-2.0.
- English word forms: Hunspell en_US dictionary (SCOWL), SCOWL licence.
- French frequencies (FrequencyWords, OpenSubtitles 2018) and the scores of the
  elided pairs (French Wikipedia): CC BY-SA 4.0.
