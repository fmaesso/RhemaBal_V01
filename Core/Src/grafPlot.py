import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import matplotlib.pyplot as plt
import numpy as np
import pickle

class GraphApp:
    def __init__(self, root):
        self.root = root
        self.root.title("Interactive Graph Application")
        self.points = []  # Lista para armazenar os pontos marcados

        # Configurar interface
        self.create_widgets()

    def create_widgets(self):
        # Frame para botoes
        button_frame = tk.Frame(self.root)
        button_frame.pack(side=tk.TOP, fill=tk.X, padx=10, pady=5)

        ttk.Button(button_frame, text="Gerar Função", command=self.generate_function).pack(side=tk.LEFT, padx=5)
        ttk.Button(button_frame, text="Salvar Gráfico", command=self.save_graph).pack(side=tk.LEFT, padx=5)
        ttk.Button(button_frame, text="Abrir Gráfico", command=self.open_graph).pack(side=tk.LEFT, padx=5)
        ttk.Button(button_frame, text="Apagar Tudo", command=self.clear_all).pack(side=tk.LEFT, padx=5)
        ttk.Button(button_frame, text="Apagar Último", command=self.clear_last_point).pack(side=tk.LEFT, padx=5)

        # Canvas para o gráfico
        self.figure, self.ax = plt.subplots()
        self.ax.set_title("Clique na grade para adicionar pontos")
        self.ax.set_xlabel("X")
        self.ax.set_ylabel("Y")
        self.canvas = plt.backends.backend_tkagg.FigureCanvasTkAgg(self.figure, master=self.root)
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)
        self.canvas.mpl_connect("button_press_event", self.add_point)

    def add_point(self, event):
        if event.xdata is not None and event.ydata is not None:
            self.points.append((event.xdata, event.ydata))
            self.update_plot()

    def update_plot(self):
        self.ax.clear()
        self.ax.set_title("Clique na grade para adicionar pontos")
        self.ax.set_xlabel("X")
        self.ax.set_ylabel("Y")

        if self.points:
            x, y = zip(*self.points)
            self.ax.plot(x, y, marker="o", linestyle="-")

        self.canvas.draw()

    def generate_function(self):
        if len(self.points) < 2:
            messagebox.showwarning("Aviso", "É necessário ter ao menos dois pontos para gerar uma função.")
            return

        x, y = zip(*self.points)
        coefficients = np.polyfit(x, y, deg=min(3, len(self.points) - 1))  # Ajusta um polinômio de grau apropriado
        equation = np.poly1d(coefficients)

        messagebox.showinfo("Função Gerada", f"Função: {equation}")
        self.ax.plot(x, equation(x), linestyle="--", label=f"{equation}")
        self.ax.legend()
        self.canvas.draw()

    def save_graph(self):
        file_path = filedialog.asksaveasfilename(defaultextension=".graph", filetypes=[("Arquivos de gráfico", "*.graph")])
        if not file_path:
            return

        try:
            with open(file_path, "wb") as file:
                pickle.dump(self.points, file)
            messagebox.showinfo("Sucesso", "Gráfico salvo com sucesso.")
        except Exception as e:
            messagebox.showerror("Erro", f"Erro ao salvar o gráfico: {e}")

    def open_graph(self):
        file_path = filedialog.askopenfilename(filetypes=[("Arquivos de gráfico", "*.graph")])
        if not file_path:
            return

        try:
            with open(file_path, "rb") as file:
                self.points = pickle.load(file)
            self.update_plot()
            messagebox.showinfo("Sucesso", "Gráfico carregado com sucesso.")
        except Exception as e:
            messagebox.showerror("Erro", f"Erro ao abrir o gráfico: {e}")

    def clear_all(self):
        self.points = []
        self.update_plot()

    def clear_last_point(self):
        if self.points:
            self.points.pop()
            self.update_plot()
        else:
            messagebox.showwarning("Aviso", "Não há pontos para apagar.")

if __name__ == "__main__":
    root = tk.Tk()
    app = GraphApp(root)
    root.mainloop()
