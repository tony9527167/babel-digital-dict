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

## Examples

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

## Structure and field rules

The `apple` example shows the required fields; all other fields are optional.
Omit fields with no content instead of writing empty values or `null`.

| Field                            | Meaning                                                                                                                            |
| -------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| `format`, `version`              | Format name and schema version.                                                                                                    |
| `language`                       | Definition language; defaults to `en`.                                                                                             |
| `translations`                   | At document level, available languages; inside a sense or example, translated text keyed by language, such as `zh-CN`.             |
| `sources`, `source_ids`          | Content provenance. A sense inherits source `default` when declared; `source_ids` overrides it. Referenced sources must exist.     |
| `headword`, `ipa`, `topics`      | Unique word spelling, pronunciation and topic tags.                                                                                |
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

Use UTF-8, LF and two-space YAML indentation. Lists preserve display order.
Headwords, source IDs and sense IDs must be unique within their respective scopes;
any `sense_id` reference must resolve to a sense of the related headword.

## Runtime lookup and display

Index lowercase headwords and word forms: `dreams`, `dreamed` and `dreamt` all
find `dream`. Combine matches for the same entry and sort prefix results by
normalized spelling, then headword.

Show the headword and first-sense preview in results; show all senses in order
in details, with scrolling or paging for long entries. Runtime encoding, index
layout and storage paths remain to be defined.
