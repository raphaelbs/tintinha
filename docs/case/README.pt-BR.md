# Guia de montagem da Gotinha Direta

Uma capinha em forma de gota para substituir a caixa branca da **Waveshare ESP32-S3-ePaper-1.54 V2 sem toque**. Tudo que vem dentro da caixa branca passa para a gota. Você não precisa comprar mais nada. O conector GPIO 2 × 6 fica rente às costas.

[Girar, abrir e desmontar em 3D](https://raphaelbs.github.io/tintinha/simulator.html#3d) · [Pronta para imprimir no MakerWorld](https://makerworld.com/pt/models/3900538-gotinha-case-for-waveshare-esp32-s3-epaper-1-54#profileId-4525606) · [Todas as peças em um 3MF](gotinha.3mf) · [Arquivos STL](stl/) · [Outras tampas](optional/) · [Testes de encaixe](fit-test/) · [Guide in English](README.md)

![Frente e costas da gota preta, com o nome tintinha gravado acima da tela e Rabisco, o passarinho, pendurado no galho do clipe](images/case.jpg)

<p align="center">
  <img src="../badge-photo.jpg" width="38%" alt="Frente do crachá impresso em cima da mesa, com a tela ligada">
  <img src="images/photo-back.jpg" width="38%" alt="Costas do crachá impresso, com o Rabisco no clipe e o GPIO rente à tampa">
</p>

**Impressa e montada (R3.3).** As fotos mostram a versão com clipe. O projeto segue o [desenho mecânico da Waveshare](https://docs.waveshare.com/ESP32-S3-ePaper-1.54/Resources-And-Documents). Cada impressora é diferente, então teste antes de sair com ela. A versão com toque tem outra pilha de tela.

## O que você reaproveita

| Da caixa branca | Qtd. | Onde vai |
| --- | ---: | --- |
| Placa e tela, em uma peça só | 1 | Na janela da frente, com a USB-C embaixo |
| Alto-falante, corpo de 15 × 11 × 4,5 mm | 1 | Entre as guias atrás da ponta da gota |
| Bateria 502535, 3,7 V 400 mAh | 1 | Entre o GPIO e os botões |
| Folha isolante verde | 1 | Entre a placa e a bateria |
| Espaçador de latão, 3 mm entre faces, corpo de 7 mm e rosca de 4 mm | 2 | Furos de cima da placa, junto ao alto-falante |
| Parafuso pontudo, cerca de 2 mm de diâmetro e 4 mm abaixo da cabeça | 2 | Furos de baixo da placa, junto à USB-C |
| Parafuso curto, cabeça de cerca de 3,5 mm | 2 | Pelo clipe até o latão, ou pela tampa 02B |

![Vista explodida, de cima para baixo: bandana, frente com tampinhas e botões, placa e tela, espaçadores, parafusos e alto-falante, folha verde, bateria, tampa, clipe e parafusos curtos](images/parts.jpg)

## O que você imprime

**Comece pelo [gotinha.3mf](gotinha.3mf),** um projeto do Bambu Studio para a A1 mini. As três primeiras mesas são a capinha, uma para cada material:

| Mesa | O que tem |
| --- | --- |
| 1. Black | Frente, tampa e clipe em preto |
| 2. Orange | Bandana e os dois botões, com a gota preta |
| 3. Black TPU | As duas tampinhas |
| 4. Other backs | Tampas 02B e 02C e o clipe liso |
| 5. Snug buttons | Os mesmos botões com menos folga |
| 6. Fit tests | As três amostras |

**Vai imprimir o TPU com bico de 0,6 mm?** Use o [gotinha-tpu-0.6.3mf](gotinha-tpu-0.6.3mf) no lugar da mesa 3. Ele traz duas cópias de cada tampinha, uma tirinha da USB-C que cabe em duas linhas e ajustes lentos. Ainda não foi impresso. Confira na prévia se essa tirinha aparece com duas linhas lado a lado.

Escolha os seus filamentos e a sua impressora antes de fatiar. Os arquivos STL abaixo servem em qualquer fatiador.

Os arquivos STL trazem as mesmas peças, uma de cada e em uma cor só. Abra em milímetros, com escala de 100%, e mantenha a orientação. O projeto usa bico de 0,4 mm.

| Peça | Material sugerido | Observações |
| --- | --- | --- |
| [01 Frente](stl/01-front-shell.stl) | PETG preto | O nome tem 0,40 mm de fundo, na face apoiada na mesa |
| [02 Tampa](stl/02-back-cover.stl) | PETG preto | Quatro molas laterais tiram a folga entre as duas peças |
| [03 Clipe](stl/03-pocket-clip.stl) | PETG preto | A barra dos parafusos é o galho do Rabisco. Ele aparece em pé quando você vira o aparelho |
| [04 Bandana](stl/04-scarf.stl) | PETG laranja ou PLA colorido | Face lisa para baixo, pinos para cima |
| [05 Plic (BOOT)](stl/05-Plic.stl) | PETG laranja e preto | Gota caindo, mais perto do cartão |
| [06 Ploc (PWR)](stl/06-Ploc.stl) | PETG laranja e preto | Gota batendo na água, mais perto da USB-C |
| [07 Tampinha da USB-C](stl/07-USB-C-plug-TPU.stl) | TPU preto | Opcional. A tirinha dobra para o lado dentro da frente |
| [08 Tampinha do microSD](stl/08-microSD-plug-TPU.stl) | TPU preto | Opcional. A tirinha entra reta |

Na prévia do fatiador, confira se as letras, o passarinho e as quatro fendas das molas aparecem abertas. PLA serve para o primeiro teste. Ele é mais quebradiço que o PETG nas molas, no clipe e nos furos dos parafusos.

**Peças de uma capinha antiga não encaixam nesta.** Imprima 01, 02 e 03 juntas.

**Os botões com desenho e a parede atrás do alto-falante são novos.** Eles só foram conferidos no modelo CAD. As fotos mostram a R3.3, em que dois clipes finos seguravam o alto-falante. Eles quebraram, então a frente agora tem uma parede inteira ali. As outras peças servem nas duas frentes.

**O desenho é uma segunda cor.** No 3MF, cada botão é uma peça só, com uma parte laranja e outra preta. Só as três primeiras camadas têm as duas cores, e o desenho fica rente ao botão. Nos arquivos STL, o desenho fica gravado com 0,6 mm de fundo, para uma cor só.

**Imprima os botões com o desenho virado para a mesa**, sem suporte e com camadas de 0,2 mm. Se algum soltar, use uma aba (brim). A folga vertical na abertura é de 0,28 mm. Se ainda balançarem, teste o par justo da mesa 5, com 0,16 mm. Ele também vem em STL, [Plic](optional/05-Plic-snug.stl) e [Ploc](optional/06-Ploc-snug.stl). Os dois pares cabem na frente R3.3 que você já imprimiu.

**Prefere as costas lisas?** Troque 02 e 03 pela [02B, presa pelos dois parafusos curtos](optional/02B-screw-on-cover.stl), ou pela [02C, de encaixe e sem parafusos](optional/02C-snap-fit-cover.stl). As duas têm o passarinho e servem na mesma frente. Há também um [clipe liso](optional/03-plain-clip.stl), sem o desenho.

![As três opções lado a lado: com clipe, com parafusos e de encaixe](images/covers.jpg)

O corpo mede **42,47 × 69,69 × 15,18 mm**, ou 43,35 × 69,69 × 20,60 mm com a bandana e o clipe.

## Teste o encaixe antes

- **Tampa.** Imprima as amostras da [frente](fit-test/front-shell-sample.stl) e da [tampa](fit-test/back-cover-sample.stl) com o mesmo material e perfil da capinha. Erga a borda cortada da tampa cerca de 2 mm, encaixe os dois dentes nas janelas e deslize 1,1 mm para o lado da USB-C. Abaixe e sinta as molas encostarem dos dois lados.
- **Tirinha da USB-C.** Imprima a [amostra da porta](fit-test/USB-C-port-sample.stl) com a [peça 07](stl/07-USB-C-plug-TPU.stl). A dobra do TPU nesse espaço ainda não foi testada.

## Confira a bateria

**Esta capinha só serve com a bateria entre o GPIO e os botões, e com o cabo passando por fora do GPIO.** O vão tem 24,4 mm no modelo da placa e a célula tem 25 mm nominais. Ela precisa entrar sem força. Pare se ficar apertada, vincada ou segurando um botão.

A célula de referência tem 4,75 mm de espessura, ou 5,30 mm com fita dupla face coberta. Sobra 1,06 mm até a tampa. Deixe a fita a pelo menos 1 mm da ponta de baixo da bateria, para os dentes da tampa passarem.

## Passe a placa e o alto-falante

Desligue, tire o cabo USB-C e o cartão microSD. Desconecte a bateria pelo conector assim que alcançá-lo. Não encoste ferramentas na bateria. Pare se ela estiver presa, estufada ou danificada. Veja as [orientações de segurança da iFixit](https://www.ifixit.com/Info/Device_Safety) (em inglês).

1. **Dobre a tirinha da USB-C com a frente vazia.** Passe a ponta pelo rasgo dentro da porta e deite a tirinha para o centro, no vão embaixo da tela. Faça isso antes de instalar a placa. A tampinha sai cerca de 7 mm antes de travar.

   <img src="images/usb-strap.svg" width="560" alt="Corte da parte de baixo da frente. A tirinha entra ao lado da porta USB-C e vira para a esquerda, no vão embaixo da tela">

2. **Coloque os botões por dentro.** As abas largas ficam do lado de dentro. Segure Plic e Ploc para fora enquanto abaixa a placa.
3. **Assente a placa pelas bordas.** Tela para a janela, USB-C embaixo. Olhando por trás, o GPIO fica à direita. Os quatro furos devem encostar nos apoios. Confira se os botões voltam sozinhos. Não aperte o vidro.
4. **Prenda a placa.** Espaçadores de latão em cima, parafusos pontudos embaixo. Alterne os lados e aperte com a mão, só até encostar. A placa precisa estar no lugar antes das roscas de 4 mm, ou elas podem bater no fundo.
5. **Encaixe o alto-falante.** A face de som, de 15 × 11 mm, aponta para a ponta da gota e os fios ficam para o lado do SPK. Deslize o corpo por trás, entre as guias e a parede. Dois frisos pequenos na parede se amassam um pouco e o seguram contra a saída de som. Os fios saem pelo rebaixo da parede. Não toque na membrana.

<p>
  <img src="images/hardware.jpg" width="56%" alt="Placa dentro da frente, vista por trás, com espaçadores de latão em cima, alto-falante entre eles e parafusos pontudos embaixo">
  <img src="images/photo-inside.jpg" width="33%" alt="A mesma etapa em uma capinha de verdade, com a bateria ainda para fora">
</p>

## Feche

1. **Ponha a folha verde sobre a placa,** seguindo os recortes.
2. **Encaixe a bateria** entre o GPIO e os botões, com os fios para cima. Passe o cabo por fora do GPIO, junto à parede, até o conector BAT. Ligue o alto-falante no SPK. Ligue a bateria por último.
3. **Coloque a tampa.** Erga o lado do alto-falante e encaixe os dois dentes nas janelas junto à USB-C. Deslize a tampa cerca de 1,1 mm para a USB-C e abaixe o topo. As quatro molas roçam nas laterais ao fechar.
4. **Coloque o clipe.** O braço aponta para a USB-C. Passe os dois pés pela tampa, sobre os espaçadores. Comece os dois parafusos curtos e alterne os lados até a barra assentar.
5. **Termine a frente.** Encaixe os dois pinos da bandana nos furos embaixo da tela, com o nó à esquerda. Passe a tirinha do microSD pelo rasgo e feche as duas tampinhas.

<p>
  <img src="images/inside.jpg" width="56%" alt="Capinha aberta, com a bateria entre o GPIO e os botões e o cabo por fora do GPIO">
  <img src="images/photo-battery.jpg" width="33%" alt="A mesma etapa em uma capinha de verdade, ao lado da tampa e do clipe">
</p>

<p>
  <img src="images/lid.jpg" width="56%" alt="Tampa, clipe e dois parafusos curtos acima da capinha aberta">
</p>

**A tampa deve fechar sem tocar na bateria nem prender um fio.** Se precisar de força, pare. Não use os parafusos para puxá-la.

A **02B** entra do mesmo jeito, com os dois parafusos curtos direto na tampa. Na **02C**, encaixe primeiro as duas abas de cima e depois aperte a borda da USB-C até o clique. Ela não usa os parafusos curtos.

Confira os botões, as portas e o som em volume baixo. Um cordão de 1 mm passa pela ponta da gota.

## Para abrir

Desligue e tire o cabo.

- **02 e 02B.** Tire os dois parafusos curtos, e o clipe se houver. Erga o lado do alto-falante e deslize a tampa para a ponta da gota até os dentes saírem.
- **02C.** Puxe a lingueta junto à USB-C para a ponta da gota com a unha e levante a borda de baixo. Depois deslize a tampa para a USB-C para soltar as abas de cima.

Teste o clipe no tecido que vai usar, sobre algo macio. Pare se a base balançar ou se um espaçador girar. A força do clipe, o desgaste e o encaixe com o tempo não foram medidos.
