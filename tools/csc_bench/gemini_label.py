"""用 Gemini 听音频给切段打「说完没有」教师标签（IndicVoices 等公开语料）。

清单 jsonl 每行 {"id", "text", "audio"(文件路径)}；结果追加写入输出 jsonl，可断点续跑。
用法：GEMINI_API_KEY=key1[,key2] python gemini_label.py <清单> <输出> [--model gemini-3.7-flash] [--batch 10] [--lang Nepali]
"""
import argparse
import base64
import json
import os
import time
import urllib.error
import urllib.request
from pathlib import Path

PROMPT = """You label end-of-utterance points for a voice dictation system.
Each clip below is a segment of spontaneous {lang} speech, cut where a voice activity detector found a pause.
For every clip, listen to the END of the audio (intonation, final words) and read its transcript, then decide:
- "complete": the speaker finished the sentence or thought at the end of the clip.
- "incomplete": the speaker stopped mid-sentence (trailing conjunction, postposition, unfinished clause,
  hesitation, rising or level intonation) and would continue the same sentence.
Judge only what is heard up to the end of the clip. Reply with JSON only:
[{{"id": "<clip id>", "verdict": "complete"|"incomplete", "confidence": 0.0-1.0}}]"""


def call(model, key, parts):
    body = json.dumps({"contents": [{"parts": parts}],
                       "generationConfig": {"responseMimeType": "application/json", "temperature": 0}}).encode()
    url = f"https://generativelanguage.googleapis.com/v1beta/models/{model}:generateContent"
    req = urllib.request.Request(url, body, {"Content-Type": "application/json", "x-goog-api-key": key})
    with urllib.request.urlopen(req, timeout=180) as r:
        out = json.load(r)
    return json.loads(out["candidates"][0]["content"]["parts"][0]["text"])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("manifest")
    ap.add_argument("out")
    ap.add_argument("--model", default="gemini-3.7-flash", help="逗号分隔多个模型，限流时轮换")
    ap.add_argument("--batch", type=int, default=10)
    ap.add_argument("--lang", default="Nepali")
    ap.add_argument("--limit", type=int, default=0)
    args = ap.parse_args()
    keys = os.environ["GEMINI_API_KEY"].split(",")

    items = [json.loads(l) for l in open(args.manifest, encoding="utf-8")]
    done = set()
    if Path(args.out).exists():
        done = {json.loads(l)["id"] for l in open(args.out, encoding="utf-8")}
    todo = [i for i in items if i["id"] not in done]
    if args.limit:
        todo = todo[:args.limit]
    print(f"{len(done)} done, {len(todo)} to label", flush=True)

    models = args.model.split(",")
    combos = [(k, m) for m in models for k in keys]
    mi = limited = 0
    wait = 5
    with open(args.out, "a", encoding="utf-8") as fout:
        i = 0
        while i < len(todo):
            batch = todo[i:i + args.batch]
            parts = [{"text": PROMPT.format(lang=args.lang)}]
            for it in batch:
                mime = "audio/flac" if it["audio"].endswith(".flac") else "audio/wav"
                parts.append({"text": f'Clip id {it["id"]}, transcript: {it["text"]}'})
                parts.append({"inline_data": {"mime_type": mime,
                                              "data": base64.b64encode(Path(it["audio"]).read_bytes()).decode()}})
            key, model = combos[mi % len(combos)]
            try:
                res = call(model, key, parts)
            except urllib.error.HTTPError as e:
                msg = e.read().decode(errors="replace")[:200]
                if e.code == 429 or e.code == 503:
                    # 免费额度按 项目×模型 分别计，限流或过载就换下一组；全部不行才退避
                    print(f"HTTP {e.code} on key{mi % len(combos) % len(keys)} {model}", flush=True)
                    mi += 1
                    limited += 1
                    if limited < len(combos):
                        continue
                    limited = 0
                if e.code == 429 or e.code >= 500:
                    print(f"HTTP {e.code}, retry in {wait}s: {msg}", flush=True)
                    time.sleep(wait)
                    wait = min(wait * 2, 600)
                    continue
                raise SystemExit(f"HTTP {e.code}: {msg}")
            except (json.JSONDecodeError, KeyError, OSError) as e:
                print(f"bad response ({e}), retry", flush=True)
                time.sleep(wait)
                continue
            wait = 5
            limited = 0
            ids ={it["id"] for it in batch}
            for r in res:
                if r.get("id") in ids and r.get("verdict") in ("complete", "incomplete"):
                    fout.write(json.dumps({"id": r["id"], "verdict": r["verdict"],
                                           "confidence": r.get("confidence"), "model": model}, ensure_ascii=False) + "\n")
            fout.flush()
            i += args.batch
            print(f"{i}/{len(todo)}", flush=True)


if __name__ == "__main__":
    main()
