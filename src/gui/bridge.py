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
        Se o binário não estiver compilado, retorna uma resposta "mock" para
        manter a GUI utilizável em modo protótipo (Graphviz / exportação local
        continuam funcionando).
        """
        cmd_str = " ".join(f'"{arg}"' if " " in arg else arg for arg in cmd)

        if not self.is_binary_ready():
            return {
                "command": cmd_str,
                "returncode": 0,
                "stdout": (
                    "[PROTÓTIPO] Binário bin/lfa_core não encontrado. "
                    "Rode 'make' para habilitar as operações em C."
                ),
                "stderr": "",
                "mock": True,
            }

        try:
            # O C imprime em UTF-8 (senão os acentos saem trocados no Windows)
            result = subprocess.run(
                cmd, capture_output=True, text=True, encoding="utf-8", errors="replace"
            )
            if result.returncode != 0:
                # Mostra só as mensagens "[erro] ..." do C, sem o prefixo
                erros = [
                    linha.removeprefix("[erro] ")
                    for linha in result.stderr.splitlines()
                    if linha.startswith("[erro] ")
                ]
                raise RuntimeError("\n".join(erros) or f"Erro na execução em C:\n{result.stderr}")
        except subprocess.TimeoutExpired:
            return {
                "command": cmd_str,
                "returncode": -1,
                "stdout": "",
                "stderr": "Execução do binário C excedeu 30 s.",
                "mock": False,
            }

        return {
            "command": cmd_str,
            "returncode": result.returncode,
            "stdout": result.stdout.strip(),
            "stderr": result.stderr.strip(),
            "mock": False,
        }

    def validate_json(self, input_json: str) -> tuple[bool, str]:
        """Roda `lfa_core --validar`. Retorna (válido, resumo ou motivo do erro)."""
        if not self.is_binary_ready():
            return True, "[AVISO] Binário C não compilado: o arquivo não foi validado."

        result = subprocess.run(
            [str(self.exe_path), "--validar", "-i", str(input_json)],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
        )
        if result.returncode == 0:
            return True, result.stdout.strip()

        # Troca o caminho completo pelo nome do arquivo no pop-up
        nome = Path(input_json).name
        linhas = []
        for linha in result.stderr.strip().splitlines():
            linha = linha.removeprefix("[erro] ").replace(str(input_json), nome)
            linhas.append(linha)
        return False, "\n".join(linhas) or "O arquivo não pôde ser lido."

    def run_operation(
        self,
        flag: str,
        input_json: str,
        output_filename: str = "resultado.json",
        key: Optional[str] = None,
    ) -> dict:
        """Executa operações de conversão ou teoria dos conjuntos.
        `key` escolhe o autômato do arquivo nas operações unárias (ex.: "automato2")."""
        output_json = self.output_dir / output_filename
        cmd = [
            str(self.exe_path),
            flag,
            "-i",
            str(input_json),
            "-o",
            str(output_json),
        ] + (["-k", key] if key else [])
        response = self._executar_subprocess(cmd)
        response["output_json"] = output_json if output_json.exists() else None
        return response

    def test_word(self, word: str, input_json: str, key: Optional[str] = None) -> dict:
        """Executa o teste unitário de uma palavra (--testar-palavra)."""
        cmd = [
            str(self.exe_path),
            "--testar-palavra",
            word,
            "-i",
            str(input_json),
        ] + (["-k", key] if key else [])
        return self._executar_subprocess(cmd)

    def test_batch(
        self,
        batch_txt: str,
        input_json: str,
        output_filename: str = "relatorio.txt",
        key: Optional[str] = None,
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
        ] + (["-k", key] if key else [])
        response = self._executar_subprocess(cmd)
        response["output_txt"] = output_txt if output_txt.exists() else None
        return response