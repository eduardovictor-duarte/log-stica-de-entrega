#include <iostream>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
using namespace std;

// ============================================================
// PACOTE
// ============================================================
struct Pacote {
    int codigo;
    string descricao;
    double peso;
    bool refrigerado;
};

// ============================================================
// DECLARACAO ANTECIPADA
// ============================================================
class Pedido;

// ============================================================
// CLASSE ABSTRATA ENTREGA
// ============================================================
class Entrega {
protected:
    string nome_;
    double pesoMaximo_;

public:
    Entrega(string nome, double pesoMaximo)
        : nome_(nome), pesoMaximo_(pesoMaximo) {}

    virtual ~Entrega() = default;

    virtual bool validarCompatibilidade(
        const Pedido& pedido, string& motivo) const = 0;

    virtual double calcularFrete(const Pedido& pedido) const = 0;
    virtual int prazoDias() const = 0;

    string nome() const { return nome_; }
    double pesoMaximo() const { return pesoMaximo_; }
};

// ============================================================
// ESTADOS DO PEDIDO
// ============================================================
enum class Estado {
    Criado,
    Coletado,
    EmTransito,
    Entregue,
    Cancelado
};

string estadoTexto(Estado estado) {
    switch (estado) {
        case Estado::Criado: return "Criado";
        case Estado::Coletado: return "Coletado";
        case Estado::EmTransito: return "Em transito";
        case Estado::Entregue: return "Entregue";
        case Estado::Cancelado: return "Cancelado";
    }
    return "Desconhecido";
}

// ============================================================
// CLASSE PEDIDO
// ============================================================
class Pedido {
private:
    int codigo_;
    string destinatario_;
    double distancia_;
    vector<Pacote> pacotes_;
    shared_ptr<Entrega> modalidade_;

    Estado estado_ = Estado::Criado;

    // Dados congelados no momento da coleta
    bool contratado_ = false;
    double precoContratado_ = 0.0;
    int prazoContratado_ = 0;
    double pesoContratado_ = 0.0;
    string modalidadeContratada_;

public:
    Pedido(int codigo, string destinatario, double distancia,
           shared_ptr<Entrega> modalidade)
        : codigo_(codigo),
          destinatario_(destinatario),
          distancia_(distancia),
          modalidade_(modalidade) {}

    int codigo() const { return codigo_; }
    double distancia() const { return distancia_; }
    Estado estado() const { return estado_; }
    const vector<Pacote>& pacotes() const { return pacotes_; }

    double pesoTotal() const {
        double total = 0.0;
        for (const auto& pacote : pacotes_) {
            total += pacote.peso;
        }
        return total;
    }

    bool adicionarPacote(const Pacote& pacote, string& motivo) {
        if (estado_ != Estado::Criado) {
            motivo = "O pedido nao pode mais ser editado.";
            return false;
        }

        if (pacote.codigo <= 0 || pacote.descricao.empty() ||
            pacote.peso <= 0) {
            motivo = "Codigo, descricao e peso positivo sao obrigatorios.";
            return false;
        }

        for (const auto& existente : pacotes_) {
            if (existente.codigo == pacote.codigo) {
                motivo = "Ja existe um pacote com esse codigo neste pedido.";
                return false;
            }
        }

        pacotes_.push_back(pacote);

        if (!modalidade_->validarCompatibilidade(*this, motivo)) {
            pacotes_.pop_back();
            return false;
        }

        return true;
    }

    bool cotar(double& preco, int& prazo, string& motivo) const {
        if (pacotes_.empty()) {
            motivo = "O pedido precisa ter pelo menos um pacote.";
            return false;
        }

        if (!modalidade_->validarCompatibilidade(*this, motivo)) {
            return false;
        }

        preco = modalidade_->calcularFrete(*this);
        prazo = modalidade_->prazoDias();
        return true;
    }

    bool coletar(string& motivo) {
        if (estado_ != Estado::Criado) {
            motivo = "Somente pedidos criados podem ser coletados.";
            return false;
        }

        double preco;
        int prazo;

        if (!cotar(preco, prazo, motivo)) {
            return false;
        }

        // Congela os dados do contrato
        precoContratado_ = round(preco * 100.0) / 100.0;
        prazoContratado_ = prazo;
        pesoContratado_ = pesoTotal();
        modalidadeContratada_ = modalidade_->nome();

        contratado_ = true;
        estado_ = Estado::Coletado;
        return true;
    }

    bool avancarEstado(string& motivo) {
        if (estado_ == Estado::Coletado) {
            estado_ = Estado::EmTransito;
            return true;
        }

        if (estado_ == Estado::EmTransito) {
            estado_ = Estado::Entregue;
            return true;
        }

        motivo = "Transicao invalida. O fluxo e Coletado -> Em transito -> Entregue.";
        return false;
    }

    bool cancelar(string& motivo) {
        if (estado_ != Estado::Criado) {
            motivo = "Somente pedidos criados podem ser cancelados.";
            return false;
        }

        estado_ = Estado::Cancelado;
        return true;
    }

    double precoRelatorio() const {
        return contratado_ ? precoContratado_ : 0.0;
    }

    int prazoRelatorio() const {
        return contratado_ ? prazoContratado_ : 0;
    }

    string modalidadeRelatorio() const {
        return contratado_ ? modalidadeContratada_ : modalidade_->nome();
    }

    bool contratado() const { return contratado_; }
};

// ============================================================
// MODALIDADE ECONOMICA
// ============================================================
class Economica : public Entrega {
public:
    Economica() : Entrega("Economica", 50.0) {}

    bool validarCompatibilidade(const Pedido& pedido,
                                string& motivo) const override {
        if (pedido.pesoTotal() <= 0) {
            motivo = "O pedido precisa ter pacotes.";
            return false;
        }

        if (pedido.pesoTotal() > pesoMaximo_) {
            motivo = "A modalidade Economica aceita ate 50 kg.";
            return false;
        }

        for (const auto& pacote : pedido.pacotes()) {
            if (pacote.refrigerado) {
                motivo = "A modalidade Economica nao aceita pacotes refrigerados.";
                return false;
            }
        }

        return true;
    }

    double calcularFrete(const Pedido& pedido) const override {
        return 8.0 + 1.20 * pedido.pesoTotal()
                   + 0.40 * pedido.distancia();
    }

    int prazoDias() const override { return 5; }
};

// ============================================================
// MODALIDADE EXPRESSA
// ============================================================
class Expressa : public Entrega {
public:
    Expressa() : Entrega("Expressa", 20.0) {}

    bool validarCompatibilidade(const Pedido& pedido,
                                string& motivo) const override {
        if (pedido.pesoTotal() <= 0) {
            motivo = "O pedido precisa ter pacotes.";
            return false;
        }

        if (pedido.pesoTotal() > pesoMaximo_) {
            motivo = "A modalidade Expressa aceita ate 20 kg.";
            return false;
        }

        for (const auto& pacote : pedido.pacotes()) {
            if (pacote.refrigerado) {
                motivo = "A modalidade Expressa nao aceita pacotes refrigerados.";
                return false;
            }
        }

        return true;
    }

    double calcularFrete(const Pedido& pedido) const override {
        return 12.0 + 1.80 * pedido.pesoTotal()
                    + 0.65 * pedido.distancia();
    }

    int prazoDias() const override { return 2; }
};

// ============================================================
// MODALIDADE REFRIGERADA
// ============================================================
class Refrigerada : public Entrega {
private:
    double temperatura_;

public:
    explicit Refrigerada(double temperatura)
        : Entrega("Refrigerada", 30.0),
          temperatura_(temperatura) {}

    bool validarCompatibilidade(const Pedido& pedido,
                                string& motivo) const override {
        if (pedido.pesoTotal() <= 0) {
            motivo = "O pedido precisa ter pacotes.";
            return false;
        }

        if (pedido.pesoTotal() > pesoMaximo_) {
            motivo = "A modalidade Refrigerada aceita ate 30 kg.";
            return false;
        }

        if (temperatura_ < -10.0 || temperatura_ > 8.0) {
            motivo = "A temperatura deve estar entre -10 e 8 graus Celsius.";
            return false;
        }

        return true;
    }

    double calcularFrete(const Pedido& pedido) const override {
        return 35.0 + 2.20 * pedido.pesoTotal()
                    + 0.80 * pedido.distancia();
    }

    int prazoDias() const override { return 3; }
};

// ============================================================
// MODALIDADE EXTRA: AGENDADA
// ============================================================
class Agendada : public Entrega {
private:
    int janelaDias_;

public:
    explicit Agendada(int janelaDias)
        : Entrega("Agendada", 40.0),
          janelaDias_(janelaDias) {}

    bool validarCompatibilidade(const Pedido& pedido,
                                string& motivo) const override {
        if (pedido.pesoTotal() <= 0) {
            motivo = "O pedido precisa ter pacotes.";
            return false;
        }

        if (pedido.pesoTotal() > pesoMaximo_) {
            motivo = "A modalidade Agendada aceita ate 40 kg.";
            return false;
        }

        if (janelaDias_ < 1 || janelaDias_ > 15) {
            motivo = "A janela deve estar entre 1 e 15 dias.";
            return false;
        }

        for (const auto& pacote : pedido.pacotes()) {
            if (pacote.refrigerado) {
                motivo = "A modalidade Agendada nao aceita pacotes refrigerados.";
                return false;
            }
        }

        return true;
    }

    double calcularFrete(const Pedido& pedido) const override {
        return 18.0 + 1.50 * pedido.pesoTotal()
                    + 0.50 * pedido.distancia()
                    + 2.00 * janelaDias_;
    }

    int prazoDias() const override { return janelaDias_; }
};

// ============================================================
// CRIACAO DA MODALIDADE
// ============================================================
shared_ptr<Entrega> criarModalidade(int opcao) {
    if (opcao == 1) return make_shared<Economica>();
    if (opcao == 2) return make_shared<Expressa>();

    if (opcao == 3) {
        double temperatura;
        cout << "Temperatura configurada (C): ";
        cin >> temperatura;
        return make_shared<Refrigerada>(temperatura);
    }

    if (opcao == 4) {
        int janela;
        cout << "Janela de entrega em dias (1 a 15): ";
        cin >> janela;
        return make_shared<Agendada>(janela);
    }

    return nullptr;
}

// ============================================================
// PROGRAMA PRINCIPAL / MENU
// ============================================================
int main() {
    vector<Pedido> pedidos;
    int opcao;

    do {
        cout << "\n========== CENTRAL DE LOGISTICA ==========\n";
        cout << "1 - Criar pedido\n";
        cout << "2 - Listar pedidos\n";
        cout << "3 - Cotar pedido\n";
        cout << "4 - Coletar pedido\n";
        cout << "5 - Avancar status\n";
        cout << "6 - Cancelar pedido\n";
        cout << "7 - Relatorio financeiro\n";
        cout << "0 - Sair\n";
        cout << "Escolha uma opcao: ";
        cin >> opcao;

        if (opcao == 1) {
            int codigo, tipo, quantidade;
            string destinatario;
            double distancia;

            cout << "Codigo do pedido: ";
            cin >> codigo;

            bool codigoExiste = false;
            for (const auto& pedido : pedidos) {
                if (pedido.codigo() == codigo) {
                    codigoExiste = true;
                    break;
                }
            }

            if (codigoExiste) {
                cout << "Erro: esse codigo de pedido ja existe.\n";
                continue;
            }

            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            cout << "Nome do destinatario: ";
            getline(cin, destinatario);

            cout << "Distancia em km: ";
            cin >> distancia;

            if (destinatario.empty() || distancia <= 0) {
                cout << "Dados invalidos. Pedido nao cadastrado.\n";
                continue;
            }

            cout << "\nModalidade:\n";
            cout << "1 - Economica\n";
            cout << "2 - Expressa\n";
            cout << "3 - Refrigerada\n";
            cout << "4 - Agendada (extensao)\n";
            cout << "Escolha: ";
            cin >> tipo;

            shared_ptr<Entrega> modalidade = criarModalidade(tipo);

            if (!modalidade) {
                cout << "Modalidade invalida.\n";
                continue;
            }

            pedidos.emplace_back(codigo, destinatario, distancia, modalidade);
            Pedido& novoPedido = pedidos.back();

            cout << "Quantidade de pacotes: ";
            cin >> quantidade;

            if (quantidade <= 0) {
                cout << "O pedido deve possuir pelo menos um pacote.\n";
                pedidos.pop_back();
                continue;
            }

            bool cadastroValido = true;

            for (int i = 0; i < quantidade; i++) {
                Pacote pacote;
                int refrigerado;

                cout << "\n--- Pacote " << i + 1 << " ---\n";
                cout << "Codigo: ";
                cin >> pacote.codigo;

                cin.ignore(numeric_limits<streamsize>::max(), '\n');

                cout << "Descricao: ";
                getline(cin, pacote.descricao);

                cout << "Peso em kg: ";
                cin >> pacote.peso;

                cout << "Precisa de refrigeracao? (1-Sim / 0-Nao): ";
                cin >> refrigerado;
                pacote.refrigerado = (refrigerado == 1);

                string motivo;

                if (!novoPedido.adicionarPacote(pacote, motivo)) {
                    cout << "Pacote recusado: " << motivo << "\n";
                    cadastroValido = false;
                    break;
                }
            }

            if (!cadastroValido) {
                cout << "Cadastro interrompido. O pedido foi removido.\n";
                pedidos.pop_back();
            } else {
                cout << "\nPedido cadastrado com sucesso!\n";
            }
        }

        else if (opcao == 2) {
            if (pedidos.empty()) {
                cout << "Nenhum pedido cadastrado.\n";
            }

            for (const auto& pedido : pedidos) {
                cout << fixed << setprecision(2);
                cout << "\nPedido: " << pedido.codigo()
                     << " | Estado: " << estadoTexto(pedido.estado())
                     << " | Peso: " << pedido.pesoTotal() << " kg"
                     << " | Modalidade: " << pedido.modalidadeRelatorio()
                     << " | Preco contratado: R$ " << pedido.precoRelatorio()
                     << " | Prazo: " << pedido.prazoRelatorio() << " dias\n";
            }
        }

        else if (opcao >= 3 && opcao <= 6) {
            int codigo;
            cout << "Digite o codigo do pedido: ";
            cin >> codigo;

            auto it = find_if(pedidos.begin(), pedidos.end(),
                [codigo](const Pedido& pedido) {
                    return pedido.codigo() == codigo;
                });

            if (it == pedidos.end()) {
                cout << "Pedido nao encontrado.\n";
                continue;
            }

            string motivo;
            bool sucesso = false;

            if (opcao == 3) {
                double preco;
                int prazo;

                sucesso = it->cotar(preco, prazo, motivo);

                if (sucesso) {
                    cout << fixed << setprecision(2);
                    cout << "Valor do frete: R$ " << preco << "\n";
                    cout << "Prazo: " << prazo << " dias\n";
                }
            }

            else if (opcao == 4) {
                sucesso = it->coletar(motivo);
            }

            else if (opcao == 5) {
                sucesso = it->avancarEstado(motivo);
            }

            else if (opcao == 6) {
                sucesso = it->cancelar(motivo);
            }

            if (opcao != 3 || !sucesso) {
                if (sucesso) {
                    cout << "Operacao realizada com sucesso.\n";
                } else {
                    cout << "Operacao recusada: " << motivo << "\n";
                }
            }
        }

        else if (opcao == 7) {
            double receitaEntregue = 0.0;
            map<string, double> totaisPorModalidade;

            for (const auto& pedido : pedidos) {
                if (pedido.contratado()) {
                    totaisPorModalidade[pedido.modalidadeRelatorio()]
                        += pedido.precoRelatorio();
                }

                if (pedido.estado() == Estado::Entregue &&
                    pedido.contratado()) {
                    receitaEntregue += pedido.precoRelatorio();
                }
            }

            cout << fixed << setprecision(2);
            cout << "\n===== RELATORIO FINANCEIRO =====\n";
            cout << "Receita de pedidos entregues: R$ "
                 << receitaEntregue << "\n";

            cout << "\nTotal por modalidade contratada:\n";
            for (const auto& item : totaisPorModalidade) {
                cout << item.first << ": R$ " << item.second << "\n";
            }
        }

        else if (opcao != 0) {
            cout << "Opcao invalida. Tente novamente.\n";
        }

    } while (opcao != 0);

    cout << "Programa encerrado.\n";
    return 0;
}
