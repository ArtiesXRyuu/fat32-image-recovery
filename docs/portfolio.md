# Portfolio and CV material

## English

Developed a Windows-first C++17 CLI for read-only FAT32 image analysis, conservative deleted-file recovery, baseline JPEG/PNG file carving, SHA-256 integrity checks and JSON/text reporting. Built reproducible CMake/CTest verification, mutation testing and AddressSanitizer coverage; the historical Windows Part 09 baseline achieved 90.7% line coverage and 99.4% function coverage.

## Türkçe

C++17 ile FAT32 imajlarında salt okunur analiz, bitişik silinmiş dosya kurtarma, JPEG/PNG File Carving, SHA-256 bütünlük doğrulaması ve JSON/metin raporlama sağlayan Windows odaklı bir CLI uygulaması geliştirdim. CMake, CTest, AddressSanitizer ve mutasyon testleriyle doğrulama altyapısı oluşturdum; Part 09 Windows ölçümlerinde %90,7 satır ve %99,4 işlev kapsamı elde edildi.

## Interview notes

Explain checked arithmetic and FAT32 bounds, LFN validation, free-cluster and active-ownership checks, structural carving versus full decoding, independent hash oracles, and staging/no-replace output publication. The project is an independent reimplementation of an incomplete university prototype, not commercial production experience. Report synthetic accuracy with its denominator. Current Linux support is experimental; stable release status is separate from private source publication.

Evidence: [Part 09](part-09-report.md), [coverage](code-coverage.md), [accuracy](recovery-accuracy.md), [benchmarks](benchmark-results.md).
