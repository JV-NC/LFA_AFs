import customtkinter as ctk
from typing import Callable


class TextRunnerPanel(ctk.CTkFrame):
    """Painel direito: teste de palavra única, teste em lote (.txt) e logs do C."""

    def __init__(
        self,
        master,
        on_test_word: Callable[[str], None],
        on_select_batch: Callable[[], None],
        on_run_batch: Callable[[], None],
        **kwargs,
    ) -> None:
        super().__init__(master, width=300, corner_radius=10, **kwargs)
        self.grid_propagate(False)
        self.grid_columnconfigure(0, weight=1)

        self._on_test_word = on_test_word
        self._on_select_batch = on_select_batch
        self._on_run_batch = on_run_batch

        self._build_ui()

    def _build_ui(self) -> None:
        # Cabeçalho
        title = ctk.CTkLabel(
            self,
            text="PAINEL DE TESTES",
            font=ctk.CTkFont(size=14, weight="bold"),
        )
        title.grid(row=0, column=0, padx=14, pady=(16, 10), sticky="ew")

        # --- Bloco 1: Teste de Palavra Única ---
        word_frame = ctk.CTkFrame(self, corner_radius=8)
        word_frame.grid(row=1, column=0, padx=12, pady=(0, 10), sticky="ew")
        word_frame.grid_columnconfigure(0, weight=1)

        ctk.CTkLabel(
            word_frame,
            text="🧪 Testar Palavra Única",
            font=ctk.CTkFont(size=12, weight="bold"),
            anchor="w",
        ).grid(row=0, column=0, padx=10, pady=(10, 6), sticky="ew")

        self.entry_word = ctk.CTkEntry(
            word_frame,
            placeholder_text="Ex: ababb (vazio ou & para λ)",
        )
        self.entry_word.grid(row=1, column=0, padx=10, pady=(0, 8), sticky="ew")
        self.entry_word.bind("<Return>", lambda _e: self._handle_test_word())

        btn_test = ctk.CTkButton(
            word_frame,
            text="Testar Palavra",
            height=32,
            command=self._handle_test_word,
        )
        btn_test.grid(row=2, column=0, padx=10, pady=(0, 8), sticky="ew")

        self.lbl_status = ctk.CTkLabel(
            word_frame,
            text="Status: AGUARDANDO",
            font=ctk.CTkFont(size=12, weight="bold"),
            corner_radius=6,
            fg_color="#334155",
            text_color="#e2e8f0",
            height=30,
        )
        self.lbl_status.grid(row=3, column=0, padx=10, pady=(0, 10), sticky="ew")

        # --- Bloco 2: Teste em Lote (.txt) ---
        batch_frame = ctk.CTkFrame(self, corner_radius=8)
        batch_frame.grid(row=2, column=0, padx=12, pady=(0, 10), sticky="ew")
        batch_frame.grid_columnconfigure(0, weight=1)

        ctk.CTkLabel(
            batch_frame,
            text="📄 Teste em Lote (.txt)",
            font=ctk.CTkFont(size=12, weight="bold"),
            anchor="w",
        ).grid(row=0, column=0, padx=10, pady=(10, 6), sticky="ew")

        btn_select_txt = ctk.CTkButton(
            batch_frame,
            text="📁 Selecionar Arquivo .txt",
            height=30,
            fg_color="#3b4252",
            hover_color="#4c566a",
            command=self._on_select_batch,
        )
        btn_select_txt.grid(row=1, column=0, padx=10, pady=(0, 6), sticky="ew")

        self.lbl_batch_file = ctk.CTkLabel(
            batch_frame,
            text="Nenhum lote selecionado",
            font=ctk.CTkFont(size=11),
            text_color="gray",
            wraplength=240,
        )
        self.lbl_batch_file.grid(row=2, column=0, padx=10, pady=(0, 6), sticky="ew")

        btn_run_batch = ctk.CTkButton(
            batch_frame,
            text="Gerar Relatório",
            height=32,
            command=self._on_run_batch,
        )
        btn_run_batch.grid(row=3, column=0, padx=10, pady=(0, 10), sticky="ew")

        # --- Bloco 3: Logs do Core em C ---
        log_header = ctk.CTkFrame(self, fg_color="transparent")
        log_header.grid(row=3, column=0, padx=12, pady=(4, 4), sticky="ew")
        log_header.grid_columnconfigure(0, weight=1)

        ctk.CTkLabel(
            log_header,
            text="📜 Logs do C (CLI / Subprocess)",
            font=ctk.CTkFont(size=12, weight="bold"),
            anchor="w",
        ).grid(row=0, column=0, sticky="w")

        btn_clear = ctk.CTkButton(
            log_header,
            text="Limpar",
            width=56,
            height=24,
            font=ctk.CTkFont(size=11),
            fg_color="#475569",
            hover_color="#64748b",
            command=self.clear_logs,
        )
        btn_clear.grid(row=0, column=1, sticky="e")

        self.grid_rowconfigure(4, weight=1)

        self.txt_logs = ctk.CTkTextbox(
            self,
            font=ctk.CTkFont(family="Consolas", size=11),
            corner_radius=8,
            wrap="word",
        )
        self.txt_logs.grid(row=4, column=0, padx=12, pady=(0, 12), sticky="nsew")
        self.txt_logs.configure(state="disabled")

    def _handle_test_word(self) -> None:
        word = self.entry_word.get().strip()
        self._on_test_word(word)

    def set_word_status(self, status_text: str, mode: str = "neutral") -> None:
        colors = {
            "accepted": ("#15803d", "#ffffff"),
            "rejected": ("#b91c1c", "#ffffff"),
            "mock": ("#b45309", "#ffffff"),
            "neutral": ("#334155", "#e2e8f0"),
        }
        fg, txt = colors.get(mode, colors["neutral"])
        self.lbl_status.configure(text=f"Status: {status_text}", fg_color=fg, text_color=txt)

    def set_batch_filename(self, filename: str) -> None:
        self.lbl_batch_file.configure(text=f"Lote: {filename}", text_color="#60a5fa")

    def append_log(self, message: str) -> None:
        self.txt_logs.configure(state="normal")
        self.txt_logs.insert("end", f"{message}\n")
        self.txt_logs.see("end")
        self.txt_logs.configure(state="disabled")

    def clear_logs(self) -> None:
        self.txt_logs.configure(state="normal")
        self.txt_logs.delete("1.0", "end")
        self.txt_logs.configure(state="disabled")