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
    # Enforce strictly offline inference (no silent model downloads during a job)
    os.environ["HF_HUB_OFFLINE"] = "1"
    os.environ["TORCH_HUB_OFFLINE"] = "1"

    max_threads = max(1, min(16, int(req.get("maxCpuThreads", 4))))
    os.environ["OMP_NUM_THREADS"] = str(max_threads)
    os.environ["MKL_NUM_THREADS"] = str(max_threads)

    try:
        import torch  # type: ignore

        torch.set_num_threads(max_threads)
    except ImportError:
        return {
            "event": "result",
            "ok": False,
            "state": "failed",
            "jobId": req.get("jobId", ""),
            "device": "none",
            "artifacts": [],
            "warnings": [],
            "error": "MODEL_OR_RUNTIME_NOT_INSTALLED: Instala el entorno IA local con scripts/setup-local-ai.ps1 -AcceptDownload.",
        }

    return {
        "event": "result",
        "ok": False,
        "state": "failed",
        "jobId": req.get("jobId", ""),
        "device": "none",
        "artifacts": [],
        "warnings": [],
        "error": "STEM_BACKEND_PENDING_NX03: El motor de separacion de stems se conectara en la fase NX-03 tras evaluar htdemucs_6s y RoFormer.",
    }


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
