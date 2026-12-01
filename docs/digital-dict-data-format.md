# Digital Dictionary Data Format (DDDF)

DDDF is a way to describe digital dictionary data in two forms:

- **Source format:** human-readable, editable UTF-8 YAML. It is the source of
  truth for maintaining English definitions and other dictionary content.
- **Runtime format:** a compact representation generated from the source for
  program lookup on the device. It may include search indexes and compression;
  its binary layout, index structure and compression method are not decided yet.
  It must support efficient prefix lookup and entry retrieval without loading
  the entire dictionary into RAM. Compression, if used, should allow individual
  entries or bounded blocks to be decoded independently.

The workflow is: edit YAML source, validate and convert it, then deploy the
generated runtime data to the device. Runtime files are regenerated from source
rather than edited by hand. Both forms represent the same logical dictionary
content, though the runtime representation may reorganize it for lookup.

An _entry_ includes
attributes such as a headword, pronunciations, word forms, and senses grouped by
part of speech. Additional attributes may be introduced as the format evolves.
Examples and usage notes belong to individual senses so their meanings stay clear.

This document proposes version 1 of the source structure.

TODO: implement DDDF conversion, indexing, loading and multilingual display.

## Source format v1

### Examples

The minimal example uses `apple` to show the required structure.

```yaml
format: DDDF
version: 1

entries:
  - headword: apple
    parts_of_speech:
      - part_of_speech: noun
        senses:
          - id: apple.1
            definition: a round fruit with green, red, or yellow skin
```

The following complete YAML document uses `dream` to demonstrate noun and verb
senses, alternative inflections and related words. It includes three core
word senses rather than every meaning of the word.
Definitions, translations and sentences below are written for this example.

<!-- cspell:ignore driːm -->

```yaml
format: DDDF
version: 1
language: en
translations:
  - zh-CN

sources:
  - id: default # Used when a sense omits source_ids.
    name: Project-authored example content
    license: MIT
    attribution: babel-digital-dict contributors
    url: "https://github.com/tony9527167/babel-digital-dict"

  - id: chatgpt-6_1-sol
    name: ChatGPT 6.1 Sol generated content
    license: Public Domain

entries:
  - headword: dream
    topics:
      - sleep
      - hopes
    ipa: "driːm"
    word_forms:
      - form: dreams
        kind: plural
        part_of_speech: noun
      - form: dreams
        kind: third_person_singular
        part_of_speech: verb
      - form: dreamed
        kind: past_tense
        part_of_speech: verb
      - form: dreamt
        kind: past_tense
        part_of_speech: verb
      - form: dreamed
        kind: past_participle
        part_of_speech: verb
      - form: dreamt
        kind: past_participle
        part_of_speech: verb
      - form: dreaming
        kind: present_participle
        part_of_speech: verb
    parts_of_speech:
      - part_of_speech: noun
        senses:
          - id: dream.1
            definition: An experience of images, events or feelings in your mind while you sleep.
            translations:
              zh-CN: 梦；睡梦
            codes:
              - C
            examples:
              - text: In my dream, I was walking through a forest of blue trees.
                translations:
                  zh-CN: 梦里，我走在一片蓝色树林中。
          - id: dream.2
            definition: Something you strongly hope to achieve or experience.
            translations:
              zh-CN: 梦想；愿望
            codes:
              - C
            usage_notes: Often followed by "of" and a noun or an -ing form, or by a to-infinitive.
            examples:
              - text: Her dream is to open a small bookshop by the sea.
                translations:
                  zh-CN: 她的梦想是在海边开一家小书店。
            relations:
              - type: synonym
                headword: ambition
      - part_of_speech: verb
        senses:
          - id: dream.3
            definition: To experience images, events or feelings in your mind while sleeping.
            source_ids:
              - chatgpt-6_1-sol
            translations:
              zh-CN: 做梦；梦见
            codes:
              - I
              - T
            usage_notes: Both dreamed and dreamt are accepted past-tense and past-participle forms.
            examples:
              - text: I dreamed about the mountains last night.
                translations:
                  zh-CN: 我昨晚梦见了群山。
              - text: She dreamt that her house could fly.
                translations:
                  zh-CN: 她梦见自己的房子会飞。
```

### Structure and field rules

The `apple` example shows the required fields for a full entry; spelling references
use only `headword` and `ref`. All other fields are optional.
Omit fields with no content instead of writing empty values or `null`.

| Field                            | Meaning                                                                                                                            |
| -------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| `format`, `version`              | Format name and schema version.                                                                                                    |
| `language`                       | Definition language; defaults to `en`.                                                                                             |
| `translations`                   | At document level, available languages; inside a sense or example, translated text keyed by language, such as `zh-CN`.             |
| `sources`, `source_ids`          | Content provenance. A sense inherits source `default` when declared; `source_ids` overrides it. Referenced sources must exist.     |
| `headword`, `ipa`, `topics`      | Unique word spelling, pronunciation and topic tags. Use UK spelling for full entries.                                              |
| `ref`                            | Target headword for a spelling-only reference entry; omit all fields except `headword` and `ref`.                                  |
| `word_forms`                     | Inflections, identified by `form`, `kind` and `part_of_speech`; alternatives such as `dreamed` and `dreamt` use separate items.    |
| `parts_of_speech`, `senses`      | Meanings grouped by full part-of-speech names, such as `noun` and `verb`. Each group contains at least one sense.                  |
| Sense `id`, `definition`         | Unique meaning ID and English definition. Number across all parts of speech: `dream.1`–`dream.3`. Keep IDs stable when reordering. |
| `codes`, `labels`, `usage_notes` | Grammar codes, register/domain labels and usage guidance for that sense.                                                           |
| `examples`                       | Sentences under `text`, with optional translations.                                                                                |
| `relations`                      | Related words: `type` (`synonym`, `antonym`, `see_also`) and `headword`; optional `sense_id` identifies a specific meaning.        |

Use [Cambridge grammar codes](https://dictionary.cambridge.org/help/codes.html)
without brackets: `C` = countable, `U` = uncountable or singular, `I` = intransitive,
`T` = transitive. Listing `I` and `T` allows either use. Keep usage labels such as
`informal` or `legal` in `labels`.

The `ipa` field always contains the UK International Phonetic Alphabet (IPA)
representation in DDDF v1 and compact DDDC v1.

Use UTF-8, LF and two-space YAML indentation. Double-quote all `ipa` values.
Lists preserve display order.
Headwords, source IDs and sense IDs must be unique within their respective scopes;
any `sense_id` reference must resolve to a sense of the related headword.

### Spelling references

Keep definitions under the UK headword. An equivalent US spelling uses a reference:

```yaml
- headword: colour
  parts_of_speech:
    - part_of_speech: noun
      senses:
        - id: colour.1
          definition: The visual quality that distinguishes red, blue, green, and other hues.
          examples:
            - text: Choose a colour that matches your curtains.

- headword: color
  ref: colour
```

A reference contains only `headword` and `ref`. Its target must be a full entry in
the same dictionary, including across source files. Self-references, reference
chains, and cycles are invalid. Merge distinct senses and topic tags into the
target before replacing an entry with a reference. Preserve US inflections in
the target's `word_forms` so they remain searchable.

Only merge equivalent spellings. Keep separate entries when UK usage differs
by meaning or part of speech, such as `story`/`storey`, `tire`/`tyre`,
`program`/`programme`, and `license`/`licence`.

Each sense in this IELTS dictionary should have at least one natural, modern
example sentence illustrating that sense and part of speech. Reference entries
inherit examples and all other content from their targets.

### Runtime lookup and display

Index lowercase headwords and word forms: `dreams`, `dreamed` and `dreamt` all
find `dream`. Combine matches for the same entry and sort prefix results by
normalized spelling, then headword.

Index reference headwords as aliases of their targets. Resolve a reference before
retrieving content, show the UK headword, and deduplicate results by target headword.

Show the headword and first-sense preview in results; show all senses in order
in details, with scrolling or paging for long entries. Runtime encoding, index
layout and storage paths remain to be defined.

## Compact format v1

Compact files use the `.dddc` extension.
All integers are unsigned and stored in little-endian order.
All text uses UTF-8. Offsets are byte offsets from the file start.

Compact file contains sections in order:

1. header
2. metadata
3. search directory
4. search keys
5. entry directory
6. entry data

### Headers

The header occupies 40 bytes.

| field                   | type    | note              |
| ----------------------- | ------- | ----------------- |
| magic                   | 4 bytes | ASCII `DDDC`      |
| version                 | uint32  | 1                 |
| compression             | uint32  | 0, no compression |
| entry_count             | uint32  |
| search_count            | uint32  |
| metadata_offset         | uint32  |
| search_directory_offset | uint32  |
| search keys_offset      | uint32  |
| entry_directory_offset  | uint32  |
| entry_data_offset       | uint32  |

### Metadata

One MessagePack map occupied the bytes between metadata_offset and search_directory_offset.
It preserves the source language, translation languages and source attribution.

The metadata map contains a `docs` list, in source filename order.
Each item preserves that document's language, translation languages,
and source declarations.

### Search directory and keys

Each search record occupies 12 bytes:

| field      | type   | note                              |
| ---------- | ------ | --------------------------------- |
| key_offset | uint32 | absolute offset of the search key |
| key_length | uint32 | search key length in bytes        |
| entry_id   | uint32 | zero-based full-entry ID          |

eys are lowercase headwords, reference headwords and word forms.
Keys have no terminating NUL byte.

Records are sorted by UTF-8 key bytes, then target headword bytes.
Duplicate pairs of key and entry_id are removed.
Multiple entries may share a search key.

### Entry directory and data

Entry IDs are assigned by sorting full headwords by UTF-8 bytes.

Each entry directory record occupies 8 bytes:

| Field       | Type   | Meaning                              |
| ----------- | ------ | ------------------------------------ |
| data_offset | uint32 | Absolute offset of the encoded entry |
| data_length | uint32 | Encoded entry length in bytes        |

Each full entry is encoded independently as a MessagePack map,
preserving its source fields and list order.

Reference entries have no entry data. Their search keys point
directly to the target full entry.
