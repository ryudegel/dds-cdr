# Initial engine vs final candidate performance
Baseline ba20a73c4020f9d18327fbdd7189b1fb85dd2bdb; candidate d3c7a25f8e92605dbfe1505561ef101f092c1de1. No source changes. All 16/22 production blobs verified against remote trees. See analysis-evidence.tar.xz for local-core-blobs.txt, driver.log, analysis.log and summary.csv (224 group rows). Results are Linux x86_64 AMD EPYC 9V74, GCC14.2 C++17 O3 NDEBUG, pinned CPU0. Independent golden wire and roundtrip checked for every call. 7 fixtures x 8 sizes x 2 versions x 2 orders x 4 modes = 896 conditions/profile; 5 profiles x 7 alternating rounds = 31,360 batches, 9,133,600 timed API calls. 128B,256B,1KiB,4KiB,64KiB,128KiB,1MiB,10MiB payload. Profiles 0 legacy,1 Basic default,2 Basic unlimited,3 Strict default,4 Strict unlimited. Unlimited means SIZE_MAX work/byte budget, retains depth 128 and sample limit. Modes 0 fresh write,1 reused write,2 fresh read,3 reused read. Fixture 0 octet,1 uint32,2 uint64 sequence,3 ASCII,4 Korean UTF8,5 mixed UTF8,6 UTF16 BMP. Both owned input; bind/reset/config/setup and result comparisons outside timing. Old load(nullptr,0) releases capacity; reused mode measures actual common API behavior. Individual call timing includes clock overhead; 2 repetitions per batch at 1/10MiB, 7 batch means, not P99. Ratios are candidate/legacy time (smaller better), median of 7 batch means per condition then group median over 16 conditions >=64KiB. Results synthetic, not entire engine or product/adapter performance.

|Fixture|Basic fresh write|reuse write|fresh read|reuse read|Strict fresh write|reuse write|fresh read|reuse read|
|---|---:|---:|---:|---:|---:|---:|---:|---:|
|Octet|.9458|.7118|.7125|.6704|.9326|.7144|.7467|.6654|
|UInt32|.3621|.2820|.6461|.4011|.3730|.2805|.6398|.3796|
|UInt64|.6080|.2896|.6608|.3484|.6266|.2956|.6358|.3520|
|ASCII|.5120|.5882|.9839|.9754|.5885|1.1054|1.8665|1.9125|
|Korean UTF8|.4893|.5852|.9492|.9693|1.3793|5.0630|8.0856|9.1058|
|Mixed UTF8|.5031|.5856|.9763|.9702|1.2482|4.7274|7.7272|8.1534|
|UTF16|.5813|.2539|.6649|.3471|.6976|.3544|1.3593|.5528|

All Basic large group medians improve but individual conditions regress and small fresh UTF8 read group medians ~1.09–1.10. Strict Korean/mixed read substantially slower (worst condition group ratio 9.8319), not like-for-like because legacy lacks strict Unicode validation. Preserve Basic default/Strict opt-in without weakening either. Default/unlimited median ratio (unlimited/default) large Basic 1.001405, Strict .998509; small 1.001949/.997865. Not a proof budget costs nothing. Policy probe confirms differences and rollback at exact byte budget; see original logs. At 1MiB XCDR2 LE ordinary new/new[] calls for ASCII/UTF16/octet: fresh write 3/2/2 -> 2/2/2, reused write 3/2/2 -> 0/0/0, fresh read 1/1/1 unchanged, reused read 1/1/1 -> 0/0/0. Counts limited to calls, exclude input binding/setup/custom allocators.

## Replay
Use exact baseline checkout and exact candidate checkout; place them in a work directory as base/<checkout> and candidate/. Copy the three scripts/sources (bench-final.cpp, probe-policy.cpp, run.sh, analyze.py) into evidence/. Use bash and Python pandas for analysis only.
```bash
CANDIDATE="$PWD/candidate" bash evidence/run.sh > evidence/driver.log 2>&1
python evidence/analyze.py > evidence/analysis.log
base=$(echo base/*)
g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$base/include" evidence/probe-policy.cpp "$base"/src/*.cpp -o probe-old
g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -DNEW_ENGINE -Icandidate/include evidence/probe-policy.cpp candidate/src/*.cpp -o probe-new
./probe-old > evidence/policy-old.log
./probe-new > evidence/policy-new.log
```
Adjust CPU affinity if CPU0 unavailable. No Actions or paid resources. Prior candidate full Release and sanitizer 39/39; no new full CTest here.

## Evidence identity and archive limits
- bench-final.cpp SHA256 2c9042f8948acf317dbbe79c863392a0c6677c53466c2c6827ad9c53140cbb90, blob ec8f01048e9b8d71f17b5cc34276f621de5ddc78
- probe-policy.cpp SHA256 c96d5300484c2c4d537437fe55fd8fabe53157c5aa58123e0ea9137af86b56ef, blob f35e571faeda241362a5d353958b0828016a665a
- run.sh SHA256 08c227176a4f46cfdb397b72961e1d37912de35b402d648280bf05449700f7d3, blob a1b21b1e42249691ef972170cfc3a36a246540dd
- analyze.py SHA256 a8d0185c782bc6c0943795e947635c678851f761557d081ec66004c5576e9c10, blob 44d0b6a8e6ef1e53aa6a30a271d3e2d3a9e5ad3a
- policy-old.log SHA256 81c2062302bc6073ca2a4df8b6c9c840c910c3f9ef325ecaf053e0735028d956, blob 363d3294bf97a915579c7d7ef3f8a39aebd85837
- policy-new.log SHA256 bcb2f759f00f55fba881efd0e5d9267ce13bb35567d5c5e47b2fde468b6d60d7, blob 941f2bc8cfdb72418a6c3fd024adbfc9e3f0e792
- representative-raw.tar.xz contains exact original p0-r1.csv, SHA256 4bb58d03440c7867943e7f71225ddac3af904ba39f6d2215767b348398c2c81f, blob eb74d3ff112096b40e92ab57039c049de00fd9dc
- analysis-evidence.tar.xz contains original driver log, source identity manifest, derived summary and analysis log, SHA256 d7e30e9d7bf57e71ba9184a2d12d66d84c6ccb57258501cbf86cf1df5f075872, blob 7abf2caca6423c31b7780858bc5097fbb35c5137
- RAW_SHA256SUMS.txt covers all 35 raw CSVs.
- Full backup dds-cdr-initial-vs-final-validation.zip, SHA256 03020e9a856b906f704bf10f78e63a2b3f73574fb78e033bd8f7a04336dc4598, 146 entries verified, 406055 bytes. User attachment contains full raw CSVs, both source snapshots, all ratios/summary and per-file SHA manifest, no binaries. Remaining 34 raw CSVs not copied to GitHub (no direct container-file binary upload); retain full original evidence in backup and mark remote archiving pending. No claim of complete remote archival.
Next ABI/platform/vendor/fuzz/review, actual product integration performance. Phase-1 signoff still open.
