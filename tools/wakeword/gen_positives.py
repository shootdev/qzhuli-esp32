"""用 edge-tts 批量生成「你好 Q助理」中文唤醒词正样本（免费，多音色×语速×音高）。
输出 16kHz 单声道 wav，直接喂给 openWakeWord 的 augment/train 步骤。
用法: python3 gen_positives.py <输出目录> <目标条数>
"""
import asyncio, os, sys, itertools, subprocess, hashlib
import edge_tts

VOICES = [v for v in [
    "zh-CN-XiaoxiaoNeural", "zh-CN-XiaoyiNeural", "zh-CN-YunxiNeural", "zh-CN-YunjianNeural",
    "zh-CN-YunyangNeural", "zh-CN-YunxiaNeural", "zh-CN-YunzeNeural", "zh-CN-XiaohanNeural",
    "zh-CN-XiaomengNeural", "zh-CN-XiaomoNeural", "zh-CN-XiaoqiuNeural", "zh-CN-XiaoruiNeural",
    "zh-CN-XiaoshuangNeural", "zh-CN-XiaoyanNeural", "zh-CN-XiaoyouNeural", "zh-CN-YunfengNeural",
    "zh-CN-YunhaoNeural", "zh-CN-YunxiaNeural", "zh-CN-liaoning-XiaobeiNeural", "zh-CN-shaanxi-XiaoniNeural",
]]

TEXTS = ["你好，Q助理", "你好Q助理", "你好，Q 助理", "你好,Q助理"]

RATES = ["-20%", "-10%", "+0%", "+10%", "+20%", "+30%"]
PITCHES = ["-15Hz", "-8Hz", "+0Hz", "+8Hz", "+15Hz", "+25Hz"]

OUT = sys.argv[1] if len(sys.argv) > 1 else "./positive_train"
TARGET = int(sys.argv[2]) if len(sys.argv) > 2 else 300
os.makedirs(OUT, exist_ok=True)


def to_wav(mp3, wav):
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", mp3, "-ar", "16000", "-ac", "1", wav], check=True)


async def one(voice, text, rate, pitch, idx):
    mp3 = os.path.join(OUT, f"t{idx}.mp3")
    wav = os.path.join(OUT, f"pos_{idx:05d}.wav")
    if os.path.exists(wav) and os.path.getsize(wav) > 2000:
        return True
    try:
        comm = edge_tts.Communicate(text, voice, rate=rate, pitch=pitch)
        await comm.save(mp3)
        to_wav(mp3, wav)
        os.remove(mp3)
        return True
    except Exception as e:
        print("ERR", voice, text, rate, pitch, e)
        try:
            os.remove(mp3)
        except Exception:
            pass
        return False


async def main():
    combos = list(itertools.product(VOICES, TEXTS, RATES, PITCHES))
    print(f"组合总数 {len(combos)}，目标 {TARGET}")
    sem = asyncio.Semaphore(8)   # 并发 8 路，edge-tts 服务端可承受；串行太慢（~2s/条）
    done = 0
    lock = asyncio.Lock()

    async def worker(idx, v, t, r, p):
        nonlocal done
        async with sem:
            ok = await one(v, t, r, p, idx)
            if ok:
                async with lock:
                    done += 1
                    if done % 50 == 0:
                        print(f"  已生成 {done}", flush=True)

    await asyncio.gather(*[worker(i, v, t, r, p) for i, (v, t, r, p) in enumerate(combos[:TARGET])])
    files = [f for f in os.listdir(OUT) if f.endswith(".wav")]
    print(f"完成：{len(files)} 个 wav 在 {OUT}")


asyncio.run(main())
