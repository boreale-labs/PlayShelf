<!-- translated from docs/troubleshooting.md, sha256 0d5cc33f65d4 -->
# Solução de problemas

O que fazer quando um catálogo não pode ser lido, um servidor não é encontrado, um download falha ou um jogo instalado não inicia, e como enviar um relatório.

## O catálogo não pode ser lido

*Não foi possível ler o catálogo*, com o motivo:

- **o servidor não responde**: verifique se ele está ligado e se este console está conectado à rede.
- **Não conectado**: entre pela pergunta que o Pulka faz ou pelo perfil do servidor. Veja [Pareamento](servers.md#pareamento).
- **sua sessão foi encerrada**: o servidor não aceita mais este console, porque ele foi retirado lá ou o acesso dele expirou. Entre de novo quando o Pulka oferecer.
- **recusado (a chave do servidor não é a fixada)**: o servidor foi reinstalado ou recebeu outro certificado. Escolha *Este console › Sair* no perfil do servidor e entre de novo, depois de comparar a nova chave. Veja [Certificados](servers.md#certificados).
- **outro servidor que não o que foi pareado**: o endereço agora responde com outro servidor; confira-o, ou pareie de novo.
- **o servidor não fala Lantern**: o endereço não é o de um servidor Lantern. Um servidor de outro tipo precisa de uma [ponte](https://github.com/boreale-labs/lantern-bridge).

**Ler de novo**, sob o catálogo, lê-o do servidor mais uma vez.

## Nenhum servidor encontrado na rede

*Procurar nesta rede* lista os servidores que respondem a uma requisição de descoberta na porta UDP 47115 (os servidores Lantern respondem). Nada encontrado:

- o servidor está desligado, ou em outra rede que não a do console (um Wi-Fi de visitantes, uma sub-rede diferente);
- um firewall no computador do servidor bloqueia a porta UDP 47115;
- o servidor não responde à descoberta: adicione-o à mão com *Adicionar um servidor* e o endereço `https://` dele.

## Um download falha

O pacote diz por quê, com o que fazer: veja [Quando um download para](downloads.md#quando-um-download-para).

## Um jogo instalado não inicia

- sys-patch ou sigpatches estão faltando, ou são mais antigos que o firmware do console: atualize-os.
- Uma atualização ou um conteúdo adicional exige um firmware mais novo que o do console.
- O jogo base está faltando: uma atualização ou um conteúdo adicional sozinho não inicia. A página do jogo instala o que falta.

## Faltam nomes ou ícones

Um jogo conhecido só pelo nome do arquivo recebe o nome e o ícone do banco de dados de títulos: *Conexões › Informações dos jogos › Nomes e ícones › Baixar*, depois **Atualizar agora** de vez em quando. Uma fonte que falha diz isso sob *Fontes*, com o motivo. Um ícone que ainda falta vem da Nlib API quando o console está online e *Ícones e páginas de jogo pela Nlib API* está ativado; um jogo que ela não conhece só é pedido de novo quando o Pulka reinicia. Uma fonte cuja versão é uma data com mais de 45 dias mostra *sem atualização há N dias* na linha dela: ela parou de publicar, então faltam os nomes dos jogos lançados desde então (atualizar não resolve; a Nlib API ou os nomes do servidor os completam).

## Enviar um relatório

*Ajuda e sobre › Ajuda e diagnóstico*:

- **Exportar relatório de diagnóstico** salva um no cartão SD, para anexar a um relatório de bug. Ele nunca contém o número de série do console. Nem os endereços dos servidores: uma marca substitui cada um (`<server-1>`, `<server-2>`…), também no registro compartilhado.
- **Enviar um relatório…** o coloca em um gist secreto da sua conta do GitHub e mostra o link dele com um QR code.
- Sem rede nem conta alguma, o relatório pode sair do console como fotografias: no modo de desenvolvedor, *Mostrar o relatório de diagnóstico*, depois **R** o mostra como QR codes (quatro por página, o início do log deixado de fora se fossem muitos). Fotografe cada código, em qualquer ordem, e execute `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (precisa de `pip install zxing-cpp pillow zstandard`) para reconstituir o relatório; anexe ao relatório de bug o arquivo que ele grava.

Uma falha é salva como um arquivo de falha, que a próxima inicialização anuncia e oferece enviar.

## O registro

*Ajuda e sobre › Registros e relatórios* define o que o Pulka anota enquanto está em execução, em um arquivo por inicialização em `logs/sessions/` no cartão SD:

- **Nível registrado**: *Erro*, *Aviso* e *Info* (o padrão) são sempre oferecidos. *Depuração* (as etapas, com durações e códigos) e *Detalhado* (cada troca e cada valor) aparecem com o modo de desenvolvedor ativado; ao desativá-lo, o nível volta para *Info*. Um relatório de bug com Depuração é muito mais fácil de ler.
- **Tamanho de um arquivo de registro** (de 256 KB a 2 MB) e **Arquivos anteriores mantidos** (de 1 a 10): um arquivo que atinge o tamanho é fechado e um novo começa; os mais antigos além do número escolhido são excluídos.
- **Relatórios mantidos**, **Excluir relatórios após** e **Espaço para relatórios**: quantos relatórios de diagnóstico e arquivos de falha ficam, por número, idade e tamanho.
- **Abrir o registro do app** mostra as linhas desta inicialização como um terminal: a hora, uma letra para o nível (em cores), o módulo, o texto, as mais recentes embaixo. **Y** escolhe o nível exibido, **X** o módulo; o painel lateral busca, acompanha as linhas mais recentes ao vivo (e pausa), pula para o próximo erro, exporta o que é mostrado (em CSV, JSON, XLSX ou PDF, na pasta `exports/` do Pulka no cartão SD) ou o compartilha como gist do GitHub; **A** em uma linha a mostra por inteiro.

O registro nunca contém uma senha, um token nem os parâmetros de um link.

Volte ao [README](../../README.md).
