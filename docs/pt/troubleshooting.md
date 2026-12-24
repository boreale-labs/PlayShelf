<!-- translated from docs/troubleshooting.md, sha256 0d5cc33f65d4 -->
# Resolução de problemas

O que fazer quando não é possível ler um catálogo, um servidor não é encontrado, uma transferência falha ou um jogo instalado não arranca, e como enviar um relatório.

## Não é possível ler o catálogo

*Não foi possível ler o catálogo*, com o motivo:

- **o servidor não responde**: verifique se está ligado e se esta consola está ligada à rede.
- **Sessão não iniciada**: inicie sessão a partir da pergunta que o Pulka faz ou do perfil do servidor. Veja [Emparelhamento](servers.md#emparelhamento).
- **a sua sessão foi fechada**: o servidor já não aceita esta consola, porque foi retirada aí ou o seu acesso expirou. Inicie sessão de novo quando o Pulka o propuser.
- **recusado (a chave do servidor não é a que foi fixada)**: o servidor foi reinstalado ou recebeu outro certificado. Escolha *Esta consola › Terminar sessão* no perfil do servidor e inicie sessão de novo, depois de comparar a nova chave. Veja [Certificados](servers.md#certificados).
- **outro servidor que não o que foi emparelhado**: o endereço responde agora com outro servidor; verifique-o, ou emparelhe de novo.
- **o servidor não fala Lantern**: o endereço não é o de um servidor Lantern. Um servidor de outro tipo precisa de uma [ponte](https://github.com/boreale-labs/lantern-bridge).

**Voltar a ler**, sob o catálogo, lê-o de novo a partir do servidor.

## Nenhum servidor encontrado na rede

*Procurar nesta rede* lista os servidores que respondem a um pedido de descoberta na porta UDP 47115 (os servidores Lantern respondem). Nada encontrado:

- o servidor está desligado, ou noutra rede que não a da consola (um Wi-Fi de convidados, uma sub-rede diferente);
- uma firewall no computador do servidor bloqueia a porta UDP 47115;
- o servidor não responde à descoberta: adicione-o à mão com *Adicionar um servidor* e o seu endereço `https://`.

## Uma transferência falha

O pacote diz porquê, com o que fazer: veja [Quando uma transferência para](downloads.md#quando-uma-transferência-para).

## Um jogo instalado não arranca

- O sys-patch ou os sigpatches estão em falta, ou são mais antigos do que o firmware da consola: atualize-os.
- Uma atualização ou um conteúdo adicional precisa de um firmware mais recente do que o da consola.
- Falta o jogo base: uma atualização ou um conteúdo adicional sozinho não arranca. A página do jogo instala o que falta.

## Faltam nomes ou ícones

Um jogo conhecido apenas pelo nome do ficheiro recebe o seu nome e o seu ícone da base de dados de títulos: *Ligações › Informações dos jogos › Nomes e ícones › Transferir* e, de vez em quando, **Atualizar agora**. Uma fonte que falha di-lo sob *Fontes*, com o motivo. Um ícone que continua a faltar vem da Nlib API quando a consola está online e *Ícones e páginas de jogo a partir da Nlib API* está ativado; um jogo que ela não conhece só é pedido de novo quando o Pulka reinicia. Uma fonte cuja versão é uma data com mais de 45 dias mostra *sem atualização há N dias* na sua linha: deixou de publicar, por isso faltam-lhe os nomes dos jogos lançados desde então (atualizar não resolve; a Nlib API ou os nomes do servidor completam-nos).

## Enviar um relatório

*Ajuda e sobre › Ajuda e diagnóstico*:

- **Exportar relatório de diagnóstico** guarda um no cartão SD, para anexar a um relatório de erro. Nunca contém o número de série da consola. Nem os endereços dos servidores: uma marca substitui cada um (`<server-1>`, `<server-2>`…), também no registo partilhado.
- **Enviar um relatório…** coloca-o num gist secreto da sua conta GitHub e mostra a sua ligação com um código QR.
- Sem nenhuma rede nem conta, o relatório pode sair da consola como fotografias: no modo de programador, *Mostrar o relatório de diagnóstico* e depois **R** mostra-o como códigos QR (quatro por página, com o início do registo deixado de fora se fossem demasiados). Fotografe cada código, por qualquer ordem, e execute `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (precisa de `pip install zxing-cpp pillow zstandard`) para reconstituir o relatório; anexe o ficheiro que ele escreve ao relatório de erro.

Uma falha é guardada como um ficheiro de falha, que o arranque seguinte indica e propõe enviar.

## O registo

*Ajuda e sobre › Registos e relatórios* define o que o Pulka anota enquanto está em execução, num ficheiro por arranque em `logs/sessions/` no cartão SD:

- **Nível registado**: *Erro*, *Aviso* e *Info* (a predefinição) são sempre oferecidos. *Depuração* (os passos, com as suas durações e códigos) e *Detalhado* (cada troca e cada valor) aparecem com o modo de programador ativo; ao desativá-lo, o nível volta a *Info*. Um relatório de erro com Depuração é muito mais fácil de ler.
- **Tamanho de um ficheiro de registo** (de 256 KB a 2 MB) e **Ficheiros anteriores guardados** (de 1 a 10): um ficheiro que atinge o seu tamanho é fechado e começa um novo; os mais antigos além do número escolhido são apagados.
- **Relatórios mantidos**, **Apagar relatórios após** e **Espaço para relatórios**: quantos relatórios de diagnóstico e ficheiros de falha ficam, por número, idade e tamanho.
- **Abrir o registo da app** mostra as linhas deste arranque como um terminal: a hora, uma letra para o nível (a cores), o módulo, o texto, as mais recentes em baixo. **Y** escolhe o nível mostrado, **X** o módulo; o painel lateral pesquisa, segue as linhas mais recentes em direto (e faz pausa), salta para o erro seguinte, exporta o que é mostrado (em CSV, JSON, XLSX ou PDF, na pasta `exports/` do Pulka no cartão SD) ou partilha-o como gist do GitHub; **A** numa linha mostra-a por inteiro.

O registo nunca contém uma palavra-passe, um token nem os parâmetros de uma ligação.

Voltar ao [README](../../README.md).
