import sys
import subprocess  # noqa: F401 - Reservado para quando o binário C estiver pronto
from pathlib import Path
from typing import Optional


class CEngineBridge:
    """Ponte CLI entre a GUI em Python e o binário nativo em C (lfa_core)."""

    def __init__(self) -> None:
        self.base_dir = Path(__file__).resolve().parent.parent.parent
        self.bin_dir = self.base_dir / "bin"
        self.output_dir = self.base_dir / "output"
        self.output_dir.mkdir(parents=True, exist_ok=True)

        if sys.platform.startswith("win"):
            self.exe_path = self.bin_dir / "lfa_core.exe"
        else:
            self.exe_path = self.bin_dir / "lfa_core"

    def is_binary_ready(self) -> bool:
        return self.exe_path.exists()

    def _executar_subprocess(self, cmd: list[str]) -> dict:
        """
        Ponto único de chamada ao binário C via subprocess.
        Atualmente em branco (modo protótipo) até o core em C ser compilado.
        """
        cmd_str = " ".join(f'"{arg}"' if " " in arg else arg for arg in cmd)

        # ------------------------------------------------------------------
        # TODO: Descomentar abaixo quando o binário bin/lfa_core existir
        # ------------------------------------------------------------------
        # if not self.is_binary_ready():
        #     raise FileNotFoundError(
        #         f"Binário não encontrado em: {self.exe_path}. Execute 'make' primeiro."
        #     )
        #
        # result = subprocess.run(cmd, capture_output=True, text=True)
        # if result.returncode != 0:
        #     raise RuntimeError(f"Erro na execução em C:\n{result.stderr}")
        #
        # return {
        #     "command": cmd_str,
        #     "returncode": result.returncode,
        #     "stdout": result.stdout.strip(),
        #     "stderr": result.stderr.strip(),
        #     "mock": False,
        # }
        # ------------------------------------------------------------------

        # Retorno vazio/simulado do protótipo (subprocess em branco)
        return {
            "command": cmd_str,
            "returncode": 0,
            "stdout": "[PROTÓTIPO] Chamada subprocess em branco (core em C ainda não integrado).",
            "stderr": "",
            "mock": True,
        }

    def run_operation(
        self,
        flag: str,
        input_json: str,
        output_filename: str = "resultado.json",
    ) -> dict:
        """Executa operações de conversão ou teoria dos conjuntos."""
        output_json = self.output_dir / output_filename
        cmd = [
            str(self.exe_path),
            flag,
            "-i",
            str(input_json),
            "-o",
            str(output_json),
        ]
        response = self._executar_subprocess(cmd)
        response["output_json"] = output_json if output_json.exists() else None
        return response

    def test_word(self, word: str, input_json: str) -> dict:
        """Executa o teste unitário de uma palavra (--testar-palavra)."""
        cmd = [
            str(self.exe_path),
            "--testar-palavra",
            word,
            "-i",
            str(input_json),
        ]
        return self._executar_subprocess(cmd)

    def test_batch(
        self,
        batch_txt: str,
        input_json: str,
        output_filename: str = "relatorio.txt",
    ) -> dict:
        """Executa o teste em lote a partir de um arquivo .txt (--testar-lote)."""
        output_txt = self.output_dir / output_filename
        cmd = [
            str(self.exe_path),
            "--testar-lote",
            str(batch_txt),
            "-i",
            str(input_json),
            "-o",
            str(output_txt),
        ]
        response = self._executar_subprocess(cmd)
        response["output_txt"] = output_txt if output_txt.exists() else None
        return response