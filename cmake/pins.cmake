# GitHub から取るときの依存の版 (コミットに固定する。mdyomu と同じ版から始める)
#
# 隣に checkout (GLYPHWARE_DIR など) があればそちらを使う。checkout の HEAD がここと違うと configure で警告する。
#   名前                 リポジトリ                   枝                     コミット
set(KZAPP_PIN_GLYPHWARE "21dc2afc96cc399959b3e3bf525729a40aa92e6e")   # wamsoft/glyphware master
set(KZAPP_PIN_KZPOCKET  "1cc4f979ce5fb8ccc6b2e5f5d7f3f7c9a6490379")   # wamsoft/kzpocket  main
set(KZAPP_PIN_POCKETJS  "2b0c29d6f3481d48b8a2f010b870041d00f2b54c")   # wamsoft/pocketjs  krkrz-text-provider
