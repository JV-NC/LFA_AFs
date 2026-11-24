import customtkinter as ctk
from typing import Callable


class Sidebar(ctk.CTkFrame):
    """Painel esquerdo: carregamento de arquivos, operações de LFA e exportação."""

    def __init__(
        self,
        master,
        on_load_json: Callable[[], None],
        on_run_operation: Callable[[str, str], None],
        on_export_af: Callable[[], None],
        on_export_diagram: Callable[[], None],
        **kwargs,
    ) -> None:
        super().__init__(master, width=240, corner_radius=10, **kwargs)
        self.grid_propagate(False)
        self.grid_columnconfigure(0, weight=1)

        self._on_load_json = on_load_json
        self._on_run_operation = on_run_operation
        self._on_export_af = on_export_af
        self._on_export_diagram = on_export_diagram

        self._build_ui()

    def _build_ui(self) -> None:
        row = 0

        title = ctk.CTkLabel(
            self,
            text="PAINEL DE CONTROLE",
            font=ctk.CTkFont(size=14, weight="bold"),
        )
        title.grid(row=row, column=0, padx=14, pady=(16, 10), sticky="ew")
        row += 1

        btn_load = ctk.CTkButton(
            self,
            text="📁 Carregar JSON",
            height=36,
            font=ctk.CTkFont(size=13, weight="bold"),
            command=self._on_load_json,
        )
        btn_load.grid(row=row, column=0, padx=14, pady=(0, 8), sticky="ew")
        row += 1

        self.lbl_file = ctk.CTkLabel(
            self,
            text="Nenhum arquivo carregado",
            font=ctk.CTkFont(size=11),
            text_color="gray",
            wraplength=200,
        )
        self.lbl_file.grid(row=row, column=0, padx=14, pady=(0, 12), sticky="ew")
        row += 1

        # Seção 1: Conversões (Pipeline)
        lbl_conv = ctk.CTkLabel(
            self,
            text="CONVERSÕES (PIPELINE)",
            font=ctk.CTkFont(size=11, weight="bold"),
            text_color="#94a3b8",
            anchor="w",
        )
        lbl_conv.grid(row=row, column=0, padx=14, pady=(6, 4), sticky="ew")
        row += 1

        conversion_ops = [
            ("1. Remover Múlt. Iniciais", "--remover-mult-iniciais"),
            ("2. Remover λ (AFN-λ → AFN)", "--remover-lambda"),
            ("3. Determinizar (AFN → AFD)", "--determinizar"),
            ("4. Minimizar AFD", "--minimizar"),
        ]

        for label, flag in conversion_ops:
            btn = ctk.CTkButton(
                self,
                text=label,
                height=32,
                anchor="w",
                fg_color="#2b3a4a",
                hover_color="#3a4f66",
                command=lambda f=flag, l=label: self._on_run_operation(f, l),
            )
            btn.grid(row=row, column=0, padx=14, pady=3, sticky="ew")
            row += 1

        # Seção 2: Operações de Conjuntos
        lbl_sets = ctk.CTkLabel(
            self,
            text="OPERAÇÕES DE CONJUNTOS",
            font=ctk.CTkFont(size=11, weight="bold"),
            text_color="#94a3b8",
            anchor="w",
        )
        lbl_sets.grid(row=row, column=0, padx=14, pady=(14, 4), sticky="ew")
        row += 1

        set_ops = [
            ("5. Complemento (Ā)", "--complemento"),
            ("6. União (A ∪ B)", "--uniao"),
            ("7. Interseção (A ∩ B)", "--intersecao"),
            ("8. Subtração (A - B)", "--subtracao"),
        ]

        for label, flag in set_ops:
            btn = ctk.CTkButton(
                self,
                text=label,
                height=32,
                anchor="w",
                fg_color="#2d3748",
                hover_color="#4a5568",
                command=lambda f=flag, l=label: self._on_run_operation(f, l),
            )
            btn.grid(row=row, column=0, padx=14, pady=3, sticky="ew")
            row += 1

        # Espaçador flexível
        self.grid_rowconfigure(row, weight=1)
        row += 1

        btn_export_af = ctk.CTkButton(
            self,
            text="💾 Exportar AF",
            height=34,
            fg_color="#1e7e34",
            hover_color="#155724",
            font=ctk.CTkFont(size=13, weight="bold"),
            command=self._on_export_af,
        )
        btn_export_af.grid(row=row, column=0, padx=14, pady=(10, 6), sticky="ew")
        row += 1

        btn_export_diagram = ctk.CTkButton(
            self,
            text="🖼️ Exportar Diagrama",
            height=34,
            fg_color="#0f766e",
            hover_color="#115e59",
            font=ctk.CTkFont(size=13, weight="bold"),
            command=self._on_export_diagram,
        )
        btn_export_diagram.grid(row=row, column=0, padx=14, pady=(0, 16), sticky="ew")

    def set_loaded_filename(self, filename: str) -> None:
        self.lbl_file.configure(text=f"Arquivo: {filename}", text_color="#60a5fa")