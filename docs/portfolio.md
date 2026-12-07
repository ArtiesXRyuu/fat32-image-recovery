# Portfolio and CV material

## English

A Windows-first C++17 CLI for read-only FAT32 image analysis, conservative deleted-file recovery, baseline JPEG/PNG file carving, SHA-256 integrity checks and JSON/text reporting. Verification uses CMake/CTest, mutation tests and AddressSanitizer; the historical Windows Part 09 baseline achieved 90.7% line coverage and 99.4% function coverage.

## Türkçe

FAT32 imajlarında salt okunur analiz, bitişik silinmiş dosya kurtarma, JPEG/PNG File Carving, SHA-256 bütünlük doğrulaması ve JSON/metin raporlama sağlayan Windows odaklı bir C++17 CLI uygulaması. Doğrulama altyapısı CMake, CTest, AddressSanitizer ve mutasyon testlerini kullanır; Part 09 Windows ölçümlerinde %90,7 satır ve %99,4 işlev kapsamı kaydedildi.

## Interview notes

Adapt the project description to the contributions you personally performed, reviewed or validated. Preserve the distinction between original project work, tool-assisted implementation and third-party references.

Explain checked arithmetic and FAT32 bounds, LFN validation, free-cluster and active-ownership checks, structural carving versus full decoding, independent hash oracles, and staging/no-replace output publication. The project is an independent reimplementation of an incomplete university prototype, not commercial production experience. Report synthetic accuracy with its denominator. Current Linux support is experimental; stable release status is separate from private source publication.

Evidence: [Part 09](part-09-report.md), [coverage](code-coverage.md), [accuracy](recovery-accuracy.md), [benchmarks](benchmark-results.md).
