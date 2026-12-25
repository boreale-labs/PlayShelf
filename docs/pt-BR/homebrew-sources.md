<!-- translated from docs/homebrew-sources.md, sha256 a8e7bf0a71e6 -->
# Fontes de homebrew

Uma fonte é uma lista de homebrew que alguém publica em um site. O Pulka lê o [Bivouac](https://boreale-labs.github.io/Bivouac/) desde a primeira inicialização: o índice do projeto Boréale, que abre cada arquivo da lista e diz o que encontrou. Você pode adicionar outras fontes no mesmo formato. Elas não precisam de nenhum servidor de biblioteca.

## Onde aparecem

No **Catálogo** e na **Biblioteca**, escolha **Homebrew**. O dos seus servidores e o das suas fontes ficam lado a lado; o primeiro botão mantém só um deles, o seguinte uma categoria. O nome da fonte está escrito em cada homebrew que não vem do Bivouac. O mesmo homebrew em duas fontes tem duas linhas: são dois arquivos.

A ordem é o nível de qualidade, o melhor primeiro: Cume, Crista, Trilha, Vale. **Ordenar e filtrar** tem as outras.

## Antes de instalar

Um homebrew pode fazer qualquer coisa no console. A página dele diz primeiro os riscos conhecidos, o mais grave no topo, cada um com a forma de se proteger. Eles são repetidos antes da instalação.

| O que é dito | O que significa |
|---|---|
| Risco de brick | Pode impedir o console de ligar. O Pulka pergunta uma segunda vez, mantendo um botão pressionado. |
| Risco de segurança | Abre o console ou os dados dele a outros. |
| Risco de travamento | Pode travar ou fechar, ou foi feito para outra versão do sistema. |
| Riscos não verificados | Ninguém verificou. Não é mau sinal nem uma promessa. |
| Nenhum risco conhecido | Alguém procurou e não encontrou nenhum. Não é uma promessa. |

## Instalar e atualizar

O arquivo vem da página do autor. O Pulka compara o tamanho e o SHA-256 com o que a fonte informa antes de gravar qualquer coisa, e não instala nada se forem diferentes. O que um homebrew precisa é oferecido junto. Um arquivo de configurações que já esteja em `sd:/config/` nunca é substituído. Um caminho fora de `sd:/switch/` e `sd:/config/` é mostrado primeiro. Um arquivo que o Pulka não sabe abrir (um `.7z`) fica com você: a página dele abre como código QR.

- **As atualizações** vêm da fonte de onde o homebrew foi instalado, nunca de outra. **Atualizar tudo** inclui as dos servidores e as das fontes.
- **Reinício**: um homebrew que inicia com o console funciona depois de reiniciar. O Pulka avisa.
- **Não está mais na fonte**: fica no cartão SD e continua funcionando, sem atualizações.
- **Instalado à mão**: o Pulka reconhece o arquivo exato de uma fonte e pode **acompanhar as atualizações**. Quando só o nome coincide, pergunta antes de substituir qualquer coisa.
- **Sem manutenção**: a página coloca os substitutos no topo, o mais bem avaliado primeiro.

## Adicionar uma fonte

*Conexões › Fontes de homebrew › Adicionar uma fonte* aceita um endereço `https://`. O Pulka lê o endereço e mostra o nome e o site antes de você aceitar. O Bivouac não verifica nada das outras fontes: adicione só as de pessoas em quem você confia.

Cada fonte pode ser desativada, lida de novo ou removida; o Bivouac só pode ser desativado. O Pulka lê uma fonte no máximo uma vez por dia e guarda a última cópia para quando ela não responder. Quando uma fonte diz que mudou de endereço, o Pulka pergunta antes de segui-la. A lista está em `sd:/config/pulka/sources.json`.

## Publicar uma fonte

Uma fonte são alguns arquivos JSON em qualquer site: [o formato](https://github.com/boreale-labs/Bivouac/blob/main/docs/source.md) é aberto. O Pulka não lista nada que sirva à pirataria e nunca se instala a partir de uma fonte.
