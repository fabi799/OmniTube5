#!/usr/bin/env python3
"""
OmniTube 5 — Shared Local-First AI Worker (00_LOCAL_FIRST.md, ADR-0009)
- Strict stdin/stdout JSONL protocol (protocolVersion = 1), zero network ports.
- Forces offline inference env vars (HF_HUB_OFFLINE=1, TORCH_HUB_OFFLINE=1).
- Releases GPU VRAM immediately after every job so idle VRAM stays near baseline.
"""

import gc
import json
import os
import sys
import time
import traceback

PROTOCOL_VERSION = 1


def emit(obj: dict) -> None:
    obj["protocolVersion"] = PROTOCOL_VERSION
    sys.stdout.write(json.dumps(obj, ensure_ascii=False) + "\n")
    sys.stdout.flush()


def probe_hardware(req: dict) -> dict:
    info = {
        "pythonVersion": sys.version.split()[0],
        "torchInstalled": False,
        "torchVersion": "",
        "cudaAvailable": False,
        "cudaVersion": "",
        "gpuName": "",
        "computeCapability": "",
        "archList": [],
        "sm120Supported": False,
        "gpuTensorTestPassed": False,
        "cpuTensorTestPassed": False,
        "onnxRuntimeInstalled": False,
        "onnxProviders": [],
        "demucsInstalled": False,
        "audioSeparatorInstalled": False,
    }
    warnings = []

    try:
        import torch  # type: ignore

        info["torchInstalled"] = True
        info["torchVersion"] = getattr(torch, "__version__", "")
        info["cudaVersion"] = getattr(torch.version, "cuda", "") or ""

        # CPU tensor verification
        try:
            a = torch.randn((32, 32), device="cpu")
            b = torch.matmul(a, a.T)
            info["cpuTensorTestPassed"] = bool(torch.isfinite(b).all().item())
            del a, b
        except Exception as exc:
            warnings.append(f"CPU tensor test failed: {exc}")

        if torch.cuda.is_available():
            info["cudaAvailable"] = True
            info["gpuName"] = torch.cuda.get_device_name(0)
            maj, minor = torch.cuda.get_device_capability(0)
            info["computeCapability"] = f"{maj}.{minor}"
            archs = list(torch.cuda.get_arch_list()) if hasattr(torch.cuda, "get_arch_list") else []
            info["archList"] = archs
            info["sm120Supported"] = any("120" in a for a in archs)
            try:
                x = torch.randn((64, 64), device="cuda")
                y = torch.matmul(x, x.T)
                torch.cuda.synchronize()
                info["gpuTensorTestPassed"] = bool(torch.isfinite(y).all().item())
                del x, y
                torch.cuda.empty_cache()
            except Exception as exc:
                warnings.append(f"GPU tensor test failed (check Blackwell sm_120 cu128 wheel): {exc}")
    except ImportError:
        warnings.append("PyTorch no instalado en este entorno aislado.")

    try:
        import onnxruntime as ort  # type: ignore

        info["onnxRuntimeInstalled"] = True
        info["onnxProviders"] = list(ort.get_available_providers())
    except ImportError:
        pass

    for pkg_name, key in [("demucs", "demucsInstalled"), ("audio_separator", "audioSeparatorInstalled")]:
        try:
            __import__(pkg_name)
            info[key] = True
        except ImportError:
            pass

    gc.collect()
    device_used = "cuda" if info["gpuTensorTestPassed"] else ("cpu" if info["cpuTensorTestPassed"] else "none")
    return {
        "event": "result",
        "ok": True,
        "state": "completed",
        "jobId": req.get("jobId", ""),
        "device": device_used,
        "modelRevision": info["torchVersion"],
        "artifacts": [],
        "warnings": warnings,
        "metrics": info,
        "error": "",
    }


def handle_stem_separation(req: dict) -> dict:
    t0 = time.perf_counter()
    job_id = req.get("jobId", "")
    input_path = req.get("inputPath", "")
    output_dir = req.get("outputDir", "")
    model_id = req.get("modelId", "htdemucs_6s") or "htdemucs_6s"
    device_pref = (req.get("devicePreference", "auto") or "auto").lower()
    max_threads = max(1, min(16, int(req.get("maxCpuThreads", 4))))
    opts = req.get("options") if isinstance(req.get("options"), dict) else {}
    allow_download = bool(opts.get("allowInitialModelDownload", False))
    ai_root_dir = opts.get("aiRootDir", "")
    segment_sec = opts.get("segmentSeconds", None)

    if ai_root_dir:
        torch_home = os.path.join(ai_root_dir, "models", "torch_hub")
        os.makedirs(torch_home, exist_ok=True)
        os.environ["TORCH_HOME"] = torch_home

    if not allow_download:
        os.environ["HF_HUB_OFFLINE"] = "1"
        os.environ["TORCH_HUB_OFFLINE"] = "1"

    os.environ["OMP_NUM_THREADS"] = str(max_threads)
    os.environ["MKL_NUM_THREADS"] = str(max_threads)

    if not input_path or not os.path.isfile(input_path):
        return {
            "event": "result",
            "ok": False,
            "state": "failed",
            "jobId": job_id,
            "device": "none",
            "artifacts": [],
            "warnings": [],
            "error": f"Archivo de audio local no encontrado: {input_path}",
        }

    if not output_dir:
        return {
            "event": "result",
            "ok": False,
            "state": "failed",
            "jobId": job_id,
            "device": "none",
            "artifacts": [],
            "warnings": [],
            "error": "Directorio de salida no especificado.",
        }

    if model_id != "htdemucs_6s":
        return {
            "event": "result",
            "ok": False,
            "state": "failed",
            "jobId": job_id,
            "device": "none",
            "artifacts": [],
            "warnings": [],
            "error": f"Modelo no soportado aun por este worker: {model_id} (soportado: htdemucs_6s).",
        }

    try:
        import numpy as np  # type: ignore
        import soundfile as sf  # type: ignore
        import torch  # type: ignore
        import torchaudio  # type: ignore
        from demucs.apply import apply_model  # type: ignore
        from demucs.pretrained import get_model  # type: ignore
    except ImportError as exc:
        return {
            "event": "result",
            "ok": False,
            "state": "failed",
            "jobId": job_id,
            "device": "none",
            "artifacts": [],
            "warnings": [],
            "error": f"MODEL_OR_RUNTIME_NOT_INSTALLED ({exc}): Ejecuta scripts/setup-local-ai.ps1 -AcceptDownload.",
        }

    torch.set_num_threads(max_threads)
    warnings = []
    use_cuda = False
    if device_pref == "gpu":
        if not torch.cuda.is_available():
            return {
                "event": "result",
                "ok": False,
                "state": "failed",
                "jobId": job_id,
                "device": "none",
                "artifacts": [],
                "warnings": [],
                "error": "GPU CUDA solicitada pero no disponible en este runtime.",
            }
        use_cuda = True
    elif device_pref == "auto":
        use_cuda = bool(torch.cuda.is_available())
    else:
        use_cuda = False

    device = torch.device("cuda" if use_cuda else "cpu")
    device_label = torch.cuda.get_device_name(0) if use_cuda else "cpu"

    emit({"event": "progress", "jobId": job_id, "state": "progress", "progress": 0.05, "message": "Leyendo audio local...", "device": device_label})
    audio_np, orig_sr = sf.read(input_path, dtype="float32", always_2d=True)
    orig_frames = int(audio_np.shape[0])
    orig_channels = int(audio_np.shape[1])
    if orig_frames <= 0:
        return {
            "event": "result",
            "ok": False,
            "state": "failed",
            "jobId": job_id,
            "device": device_label,
            "artifacts": [],
            "warnings": [],
            "error": "El archivo de audio esta vacio (0 frames).",
        }

    # Convert to stereo (2, T) for htdemucs_6s without normalizing mix balance
    if orig_channels == 1:
        stereo_np = np.repeat(audio_np, 2, axis=1)
    elif orig_channels >= 2:
        stereo_np = audio_np[:, :2]
    else:
        stereo_np = audio_np

    wav = torch.from_numpy(stereo_np.T.copy())  # [2, T]
    audio_duration_sec = float(orig_frames) / float(orig_sr)

    emit({"event": "progress", "jobId": job_id, "state": "progress", "progress": 0.15, "message": f"Cargando modelo {model_id}...", "device": device_label})
    if use_cuda:
        torch.cuda.reset_peak_memory_stats()

    model = None
    sources = None
    peak_vram_mb = 0.0
    try:
        model = get_model(model_id)
        model.to(device)
        model.eval()
        model_sr = int(getattr(model, "samplerate", 44100))
        stem_names = list(model.sources)

        wav_for_model = wav
        if orig_sr != model_sr:
            wav_for_model = torchaudio.functional.resample(wav, orig_sr, model_sr)

        emit({"event": "progress", "jobId": job_id, "state": "progress", "progress": 0.35, "message": f"Separando {len(stem_names)} stems en {device_label}...", "device": device_label})
        apply_kwargs = {"device": device, "shifts": 1, "split": True, "overlap": 0.25, "progress": False}
        if segment_sec is not None:
            apply_kwargs["segment"] = float(segment_sec)

        with torch.no_grad():
            sources = apply_model(model, wav_for_model.unsqueeze(0), **apply_kwargs)[0].cpu()

        if use_cuda:
            torch.cuda.synchronize()
            peak_vram_mb = float(torch.cuda.max_memory_allocated()) / (1024.0 * 1024.0)

        emit({"event": "progress", "jobId": job_id, "state": "progress", "progress": 0.80, "message": "Validando y escribiendo stems WAV 24-bit...", "device": device_label})
        os.makedirs(output_dir, exist_ok=True)
        artifacts = []
        recomposed = np.zeros((orig_frames, 2), dtype=np.float32)

        for idx, name in enumerate(stem_names):
            stem_t = sources[idx]  # [2, T_model]
            if orig_sr != model_sr:
                stem_t = torchaudio.functional.resample(stem_t, model_sr, orig_sr)
            stem_np = stem_t.numpy().T  # [T, 2]

            # Guarantee exact frame alignment with original audio (zero drift)
            if stem_np.shape[0] > orig_frames:
                stem_np = stem_np[:orig_frames, :]
            elif stem_np.shape[0] < orig_frames:
                pad = np.zeros((orig_frames - stem_np.shape[0], 2), dtype=np.float32)
                stem_np = np.vstack([stem_np, pad])

            if not np.isfinite(stem_np).all():
                warnings.append(f"Stem {name} contenia muestras no finitas; saneado a 0.")
                stem_np = np.nan_to_num(stem_np, nan=0.0, posinf=0.0, neginf=0.0)

            recomposed += stem_np
            out_name = f"{name}.wav"
            out_path = os.path.join(output_dir, out_name)
            sf.write(out_path, stem_np, orig_sr, subtype="PCM_24")
            artifacts.append(out_name)

        diff = recomposed - stereo_np
        rms_diff = float(np.sqrt(np.mean(diff * diff)) + 1e-12)
        rms_orig = float(np.sqrt(np.mean(stereo_np * stereo_np)) + 1e-12)
        recomp_err_db = float(20.0 * np.log10(rms_diff / rms_orig))

        elapsed_ms = (time.perf_counter() - t0) * 1000.0
        rtf = (elapsed_ms / 1000.0) / max(audio_duration_sec, 1e-6)
        warnings.append("Stems estimados por IA (htdemucs_6s): guitarra y piano son experimentales y pueden presentar sangrado/artefactos.")

        return {
            "event": "result",
            "ok": True,
            "state": "completed",
            "jobId": job_id,
            "modelRevision": f"{model_id}-demucs",
            "device": device_label,
            "peakRamMb": 0.0,
            "peakVramMb": round(peak_vram_mb, 2),
            "artifacts": artifacts,
            "warnings": warnings,
            "metrics": {
                "sampleRate": orig_sr,
                "numFrames": orig_frames,
                "numChannels": 2,
                "audioDurationSec": round(audio_duration_sec, 3),
                "elapsedMs": round(elapsed_ms, 1),
                "rtf": round(rtf, 4),
                "recompositionErrorDb": round(recomp_err_db, 2),
                "stems": stem_names,
            },
            "error": "",
        }
    except torch.cuda.OutOfMemoryError:
        return {
            "event": "result",
            "ok": False,
            "state": "failed",
            "jobId": job_id,
            "device": device_label,
            "artifacts": [],
            "warnings": [],
            "error": "CUDA_OOM: Memoria VRAM insuficiente; reintenta con segmentSeconds=7 o modo CPU.",
        }
    finally:
        del model
        del sources
        if use_cuda:
            torch.cuda.empty_cache()
        gc.collect()


def main() -> int:
    for raw_line in sys.stdin:
        line = raw_line.strip()
        if not line:
            continue
        try:
            req = json.loads(line)
        except Exception as exc:
            emit({"event": "result", "ok": False, "state": "failed", "error": f"Invalid JSON: {exc}"})
            return 1

        if req.get("protocolVersion") != PROTOCOL_VERSION:
            emit({"event": "result", "ok": False, "state": "failed", "error": "Unsupported protocolVersion"})
            return 1

        cmd = req.get("cmd", "")
        if cmd == "cancel":
            emit({"event": "result", "ok": False, "state": "cancelled", "jobId": req.get("jobId", ""), "error": "Cancelled"})
            return 0

        if cmd == "run":
            job_type = req.get("type", "")
            emit({"event": "status", "jobId": req.get("jobId", ""), "state": "running", "progress": -1.0, "message": f"Ejecutando {job_type}..."})
            try:
                if job_type == "probeHardware":
                    res = probe_hardware(req)
                elif job_type == "stemSeparation":
                    res = handle_stem_separation(req)
                else:
                    res = {
                        "event": "result",
                        "ok": False,
                        "state": "failed",
                        "jobId": req.get("jobId", ""),
                        "error": f"Unsupported job type: {job_type}",
                    }
                emit(res)
                return 0 if res.get("ok") else 1
            except Exception:
                emit({"event": "result", "ok": False, "state": "failed", "jobId": req.get("jobId", ""), "error": traceback.format_exc()})
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
