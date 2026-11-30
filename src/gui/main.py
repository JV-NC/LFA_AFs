import sys
from pathlib import Path
from tkinter import filedialog, messagebox

import customtkinter as ctk
import graphviz
from PIL import Image

GUI_DIR = Path(__file__).resolve().parent
if str(GUI_DIR) not in sys.path:
    sys.path.insert(0, str(GUI_DIR))

from bridge import CEngineBridge
from components import Sidebar, TextRunnerPanel
from visualizer import (
    export_automaton_to_json,
    get_available_automata_keys,
    load_automaton_data,
    render_automaton_to_image,
)

# Nome da opção do seletor que mostra o resultado da última operação
RESULT_KEY = "resultado"

ctk.set_appearance_mode("dark")
ctk.set_default_color_theme("blue")


class LFAStudioApp(ctk.CTk):
    """Janela principal do LFA Studio — Simulador & Manipulador de Autômatos."""

    def __init__(self) -> None:
        super().__init__()

        self.title("LFA Studio — Simulador & Manipulador de Autômatos Finitos")
        self.geometry("1280x760")
        self.minsize(1060, 660)

        self.bridge = CEngineBridge()
        self.source_json_path: str | None = None
        self.result_json_path: str | None = None
        self.current_batch_path: str | None = None
        self.current_rendered_png: str | None = None
        self.current_automaton_key: str = "automato1"
        self.current_ctk_image: ctk.CTkImage | None = None

        self._build_layout()
        self._log_startup_info()

    def _build_layout(self) -> None:
        self.grid_columnconfigure(0, weight=0)
        self.grid_columnconfigure(1, weight=1)
        self.grid_columnconfigure(2, weight=0)
        self.grid_rowconfigure(0, weight=1)

        # 1. Painel Esquerdo
        self.sidebar = Sidebar(
            self,
            on_load_json=self.load_json_file,
            on_run_operation=self.run_automaton_operation,
            on_export_af=self.export_automaton_json,
            on_export_diagram=self.export_diagram_image,
        )
        self.sidebar.grid(row=0, column=0, padx=(12, 6), pady=12, sticky="ns")

        # 2. Painel Central
        self.center_frame = ctk.CTkFrame(self, corner_radius=10)
        self.center_frame.grid(row=0, column=1, padx=6, pady=12, sticky="nsew")
        self.center_frame.grid_columnconfigure(0, weight=1)
        self.center_frame.grid_rowconfigure(1, weight=1)

        viewer_header = ctk.CTkFrame(self.center_frame, fg_color="transparent")
        viewer_header.grid(row=0, column=0, padx=14, pady=(14, 8), sticky="ew")
        viewer_header.grid_columnconfigure(0, weight=1)

        ctk.CTkLabel(
            viewer_header,
            text="VISUALIZADOR DE DIAGRAMA",
            font=ctk.CTkFont(size=14, weight="bold"),
            anchor="w",
        ).grid(row=0, column=0, sticky="w")

        self.automaton_selector = ctk.CTkSegmentedButton(
            viewer_header,
            values=["automato1"],
            command=self._on_automaton_key_change,
        )
        self.automaton_selector.set("automato1")
        self.automaton_selector.grid(row=0, column=1, sticky="e")

        self.canvas_frame = ctk.CTkFrame(
            self.center_frame,
            corner_radius=8,
            fg_color="#1e1e1e",
        )
        self.canvas_frame.grid(row=1, column=0, padx=14, pady=(0, 10), sticky="nsew")
        self.canvas_frame.grid_columnconfigure(0, weight=1)
        self.canvas_frame.grid_rowconfigure(0, weight=1)

        self.lbl_diagram = ctk.CTkLabel(
            self.canvas_frame,
            text="Carregue um arquivo .json no painel à esquerda\npara visualizar o diagrama de estados.",
            font=ctk.CTkFont(size=13),
            text_color="#94a3b8",
        )
        self.lbl_diagram.grid(row=0, column=0, padx=16, pady=16, sticky="nsew")

        info_frame = ctk.CTkFrame(self.center_frame, corner_radius=8)
        info_frame.grid(row=2, column=0, padx=14, pady=(0, 14), sticky="ew")
        info_frame.grid_columnconfigure(0, weight=1)

        ctk.CTkLabel(
            info_frame,
            text="Informações do JSON:",
            font=ctk.CTkFont(size=12, weight="bold"),
            anchor="w",
        ).grid(row=0, column=0, padx=12, pady=(8, 4), sticky="w")

        self.lbl_json_info = ctk.CTkLabel(
            info_frame,
            text="Estados: - | Alfabeto: -\nInicial: - | Finais: -\nDescrição: -",
            font=ctk.CTkFont(family="Consolas", size=12),
            justify="left",
            anchor="w",
        )
        self.lbl_json_info.grid(row=1, column=0, padx=12, pady=(0, 10), sticky="ew")

        # 3. Painel Direito
        self.runner_panel = TextRunnerPanel(
            self,
            on_test_word=self.test_single_word,
            on_select_batch=self.select_batch_file,
            on_run_batch=self.run_batch_test,
        )
        self.runner_panel.grid(row=0, column=2, padx=(6, 12), pady=12, sticky="ns")

    def _log_startup_info(self) -> None:
        self.runner_panel.append_log("=== LFA Studio Iniciado (Modo Protótipo GUI) ===")
        status_bin = "ENCONTRADO" if self.bridge.is_binary_ready() else "NÃO COMPILADO (stub ativo)"
        self.runner_panel.append_log(f"> Binário C esperado: {self.bridge.exe_path}")
        self.runner_panel.append_log(f"> Status binário: {status_bin}\n")

    # ------------------------------------------------------------------
    # Ações de Arquivo e Visualização
    # ------------------------------------------------------------------
    def load_json_file(self) -> None:
        examples_dir = self.bridge.base_dir / "examples"
        initial_dir = str(examples_dir) if examples_dir.exists() else str(self.bridge.base_dir)

        filepath = filedialog.askopenfilename(
            title="Selecionar Autômato (JSON)",
            initialdir=initial_dir,
            filetypes=[("Arquivos JSON", "*.json"), ("Todos os arquivos", "*.*")],
        )
        if not filepath:
            return

        # Valida no C antes de abrir; com erro, mostra o pop-up e não abre
        valido, mensagem = self.bridge.validate_json(filepath)
        if not valido:
            messagebox.showerror(
                "Arquivo inválido",
                f"O arquivo '{Path(filepath).name}' não foi aberto porque tem um erro:\n\n"
                f"{mensagem}",
            )
            self.runner_panel.append_log(f"[ERRO] {Path(filepath).name} recusado: {mensagem}")
            return
        if mensagem.startswith("[AVISO]"):
            self.runner_panel.append_log(mensagem)

        try:
            keys = get_available_automata_keys(filepath)
            if not keys:
                messagebox.showwarning("JSON Inválido", "Nenhum objeto de autômato encontrado no arquivo.")
                return

            self.source_json_path = filepath
            self.result_json_path = None
            self.sidebar.set_loaded_filename(Path(filepath).name)
            self._update_selector(keys[0])

            self.runner_panel.append_log(f"> JSON carregado: {Path(filepath).name} ({', '.join(keys)})")
            self._refresh_view()
        except Exception as exc:
            messagebox.showerror("Erro ao ler JSON", str(exc))
            self.runner_panel.append_log(f"[ERRO] Falha ao carregar JSON: {exc}")

    def _selected_input(self) -> tuple[str, str]:
        """(arquivo, chave) do autômato selecionado: um do arquivo carregado ou o resultado."""
        if self.current_automaton_key == RESULT_KEY and self.result_json_path:
            return self.result_json_path, "automato1"
        return self.source_json_path, self.current_automaton_key

    def _update_selector(self, selected: str) -> None:
        """Opções do seletor: autômatos do arquivo + "resultado" (se já houver)."""
        values = get_available_automata_keys(self.source_json_path)
        if self.result_json_path:
            values.append(RESULT_KEY)
        self.automaton_selector.configure(values=values)
        self.current_automaton_key = selected
        self.automaton_selector.set(selected)

    def _on_automaton_key_change(self, selected_key: str) -> None:
        self.current_automaton_key = selected_key
        if self.source_json_path:
            self._refresh_view()

    def _refresh_view(self) -> None:
        if not self.source_json_path:
            return
        json_path, key = self._selected_input()

        try:
            data = load_automaton_data(json_path)
            af = data[key]
            estados = ", ".join(af.get("estados", [])) or "-"
            alfabeto = ", ".join(af.get("alfabeto", [])) or "-"
            inicial = af.get("estados-iniciais", af.get("estado-inicial", "-"))
            if isinstance(inicial, list):
                inicial = ", ".join(inicial) or "-"
            finais = ", ".join(af.get("estados-finais", [])) or "-"
            desc = af.get("descricao", "Sem descrição")

            self.lbl_json_info.configure(
                text=(
                    f"Estados: {estados}  |  Alfabeto: {alfabeto}\n"
                    f"Inicial: {inicial}  |  Finais: {finais}\n"
                    f"Descrição: {desc}"
                )
            )
        except Exception as exc:
            self.lbl_json_info.configure(text=f"Erro ao ler metadados: {exc}")

        try:
            out_png = self.bridge.output_dir / f"preview_{self.current_automaton_key}.png"
            rendered_file = render_automaton_to_image(
                json_path=json_path,
                output_image_path=str(out_png),
                automaton_key=key,
                dark_mode=True,
            )
            self.current_rendered_png = rendered_file
            self._display_image(rendered_file)
        except graphviz.backend.execute.ExecutableNotFound:
            self._clear_diagram(
                "Executável 'dot' do Graphviz não encontrado no PATH.\n"
                "Instale o Graphviz e adicione a pasta 'bin' ao PATH\n"
                "para renderizar os diagramas."
            )
            self.runner_panel.append_log("[AVISO] Graphviz ('dot') não encontrado no sistema.")
        except Exception as exc:
            self._clear_diagram(f"Erro ao renderizar grafo:\n{exc}")
            self.runner_panel.append_log(f"[ERRO] Renderização Graphviz: {exc}")

    def _clear_diagram(self, message: str) -> None:
        """Limpa a imagem do diagrama de forma segura (evita erro pyimage)."""
        self.current_rendered_png = None
        self.current_ctk_image = None
        self.lbl_diagram.configure(image="", text=message)

    def _display_image(self, image_path: str) -> None:
        # Lê a imagem completamente para a memória e desvincula do arquivo em disco.
        # Isso evita que renderizações sucessivas (que reescrevem o mesmo PNG) confundam
        # o Tk e causem o erro "pyimage<N> doesn't exist" ao trocar de autômato.
        with Image.open(image_path) as source:
            source.load()
            pil_img = source.copy()

        self.update_idletasks()

        max_w = max(self.canvas_frame.winfo_width() - 32, 520)
        max_h = max(self.canvas_frame.winfo_height() - 32, 360)

        img_w, img_h = pil_img.size
        scale = min(max_w / img_w, max_h / img_h, 1.0)
        display_size = (max(int(img_w * scale), 1), max(int(img_h * scale), 1))

        # Zera a imagem anterior antes de criar a nova — libera o pyimage interno
        # do CTkImage antigo antes do widget tentar redesenhá-lo.
        self.lbl_diagram.configure(image="", text="")
        self.current_ctk_image = None

        self.current_ctk_image = ctk.CTkImage(
            light_image=pil_img,
            dark_image=pil_img,
            size=display_size,
        )
        self.lbl_diagram.configure(image=self.current_ctk_image, text="")

    # ------------------------------------------------------------------
    # Operações CLI (via CEngineBridge com subprocess em branco)
    # ------------------------------------------------------------------
    def _ensure_json_loaded(self) -> bool:
        if not self.source_json_path:
            messagebox.showwarning("Atenção", "Carregue um arquivo JSON antes de executar operações.")
            return False
        return True

    def run_automaton_operation(self, flag: str, op_name: str) -> None:
        if not self._ensure_json_loaded():
            return

        binary_flags = {"--uniao", "--intersecao", "--subtracao"}
        if flag in binary_flags:
            keys = get_available_automata_keys(self.source_json_path)
            if len(keys) < 2:
                self.runner_panel.append_log(
                    f"[AVISO] '{op_name}' requer automato1 e automato2 no JSON (encontrado: {keys})."
                )

        try:
            # Binárias: sempre automato1 e automato2 do arquivo carregado.
            # Unárias: o autômato selecionado (pode ser o resultado, para encadear).
            if flag in binary_flags:
                input_json, key, entrada = self.source_json_path, None, "automato1 e automato2"
            else:
                input_json, key = self._selected_input()
                entrada = self.current_automaton_key

            res = self.bridge.run_operation(flag=flag, input_json=input_json, key=key)
            self.runner_panel.append_log(f"\n[OPERAÇÃO] {op_name} — entrada: {entrada}")
            self.runner_panel.append_log(f"$ {res['command']}")
            self.runner_panel.append_log(f"> {res['stdout']} (exit={res['returncode']})")

            avisos = [l.removeprefix("AVISO: ") for l in res["stdout"].splitlines() if l.startswith("AVISO: ")]
            if avisos:
                messagebox.showinfo(op_name, "\n".join(avisos))

            if not res["mock"] and res.get("output_json"):
                self.result_json_path = str(res["output_json"])
                self._update_selector(RESULT_KEY)
                self._refresh_view()
        except Exception as exc:
            messagebox.showerror(f"{op_name}: operação não realizada", str(exc))
            self.runner_panel.append_log(f"[ERRO] {exc}")

    def test_single_word(self, word: str) -> None:
        if not self._ensure_json_loaded():
            return

        display_word = "λ (vazia)" if word in ("", "&") else word
        try:
            json_path, key = self._selected_input()
            res = self.bridge.test_word(word=word, input_json=json_path, key=key)
            self.runner_panel.append_log(
                f"\n[TESTE UNITÁRIO] Palavra: {display_word} — em: {self.current_automaton_key}"
            )
            self.runner_panel.append_log(f"$ {res['command']}")
            self.runner_panel.append_log(f"> {res['stdout']}")

            if res["mock"]:
                self.runner_panel.set_word_status("STUB (SUBPROCESS VAZIO)", mode="mock")
            elif "ACEITA" in res["stdout"].upper():
                self.runner_panel.set_word_status("ACEITA", mode="accepted")
            else:
                self.runner_panel.set_word_status("REJEITADA", mode="rejected")
        except Exception as exc:
            messagebox.showerror("Erro no Teste", str(exc))
            self.runner_panel.append_log(f"[ERRO] {exc}")

    def select_batch_file(self) -> None:
        examples_dir = self.bridge.base_dir / "examples"
        initial_dir = str(examples_dir) if examples_dir.exists() else str(self.bridge.base_dir)

        filepath = filedialog.askopenfilename(
            title="Selecionar Lote de Palavras (.txt)",
            initialdir=initial_dir,
            filetypes=[("Arquivos de Texto", "*.txt"), ("Todos os arquivos", "*.*")],
        )
        if not filepath:
            return

        self.current_batch_path = filepath
        self.runner_panel.set_batch_filename(Path(filepath).name)
        self.runner_panel.append_log(f"> Lote selecionado: {Path(filepath).name}")

    def run_batch_test(self) -> None:
        if not self._ensure_json_loaded():
            return
        if not self.current_batch_path:
            messagebox.showwarning("Atenção", "Selecione um arquivo .txt de lote primeiro.")
            return

        try:
            json_path, key = self._selected_input()
            res = self.bridge.test_batch(
                batch_txt=self.current_batch_path,
                input_json=json_path,
                key=key,
            )
            self.runner_panel.append_log(f"\n[TESTE EM LOTE] em: {self.current_automaton_key}")
            self.runner_panel.append_log(f"$ {res['command']}")
            self.runner_panel.append_log(f"> {res['stdout']}")
        except Exception as exc:
            messagebox.showerror("Erro no Teste em Lote", str(exc))
            self.runner_panel.append_log(f"[ERRO] {exc}")

    # ------------------------------------------------------------------
    # Exportação: AF (.json) e Diagrama (PNG/SVG/PDF)
    # ------------------------------------------------------------------
    def export_automaton_json(self) -> None:
        """Exporta o autômato atual em um arquivo .json no padrão oficial de entrada."""
        if not self.source_json_path:
            messagebox.showinfo("Exportar AF", "Carregue um autômato antes de exportar.")
            return
        json_path, key = self._selected_input()

        default_name = f"{self.current_automaton_key}_exportado.json"
        dest = filedialog.asksaveasfilename(
            title="Exportar Autômato (JSON)",
            initialdir=str(self.bridge.output_dir),
            initialfile=default_name,
            defaultextension=".json",
            filetypes=[("Arquivo JSON (Autômato)", "*.json")],
        )
        if not dest:
            return

        try:
            saved_path = export_automaton_to_json(
                source_json_path=json_path,
                dest_json_path=dest,
                automaton_key=key,
            )
            self.runner_panel.append_log(
                f"> AF '{self.current_automaton_key}' exportado como JSON em: {saved_path}"
            )
            messagebox.showinfo("Exportar AF", f"Autômato salvo em:\n{saved_path}")
        except Exception as exc:
            messagebox.showerror("Erro ao Exportar AF", str(exc))
            self.runner_panel.append_log(f"[ERRO] Exportar AF: {exc}")

    def export_diagram_image(self) -> None:
        """Exporta o diagrama visual do autômato atual via Graphviz."""
        if not self.source_json_path:
            messagebox.showinfo("Exportar Diagrama", "Carregue um autômato antes de exportar o diagrama.")
            return
        json_path, key = self._selected_input()

        default_name = f"diagrama_{self.current_automaton_key}.png"
        dest = filedialog.asksaveasfilename(
            title="Exportar Diagrama do Autômato",
            initialdir=str(self.bridge.output_dir),
            initialfile=default_name,
            defaultextension=".png",
            filetypes=[
                ("Imagem PNG", "*.png"),
                ("Imagem Vetorial SVG", "*.svg"),
                ("Documento PDF", "*.pdf"),
            ],
        )
        if not dest:
            return

        try:
            saved_path = render_automaton_to_image(
                json_path=json_path,
                output_image_path=dest,
                automaton_key=key,
                dark_mode=False,
            )
            self.runner_panel.append_log(
                f"> Diagrama de '{self.current_automaton_key}' exportado em: {saved_path}"
            )
            messagebox.showinfo("Exportar Diagrama", f"Diagrama salvo em:\n{saved_path}")
        except Exception as exc:
            messagebox.showerror("Erro ao Exportar Diagrama", str(exc))
            self.runner_panel.append_log(f"[ERRO] Exportar Diagrama: {exc}")


if __name__ == "__main__":
    app = LFAStudioApp()
    app.mainloop()