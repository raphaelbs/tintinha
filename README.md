<h1 align="center">Tintinha</h1>

<p align="center">Uma gotinha de tinta que acompanha seu Google Agenda num crachá de papel eletrônico.</p>

<p align="center">
  <img src="docs/lembrete.png" width="30%" alt="Tintinha livre, com o sino avisando da reunião das 10h">
  <img src="docs/reuniao.png" width="30%" alt="Tintinha de fones diz Foco! durante a reunião de produto">
  <img src="docs/cansada.png" width="30%" alt="Na terceira reunião seguida, a Tintinha sua e diz Cansei...">
</p>

<p align="center">
  <a href="SETUP.md">Guia de instalação em inglês</a> ·
  <a href="SETUP.md#updates-over-wi-fi">Atualizações por Wi-Fi</a> ·
  <a href="SETUP.md#testing-before-a-push">Simulador</a>
</p>

Quando a Tintinha põe os fones, quem passa pela sua mesa vê que você está em reunião e a que horas ela termina. Na terceira reunião seguida, a gotinha já está suando. Se a conversa acabar mais cedo, dois toques tiram os fones.

Para ativar o tema, aperte **PWR**, vá até **Ajustes → Tela e som → Tema** e toque em **BOOT** até aparecer **Tintinha**. No menu, **PWR** percorre as opções e **BOOT** seleciona. Segure **BOOT** para voltar.

## Uma reunião às 10h

| Quando | O que acontece no crachá |
| --- | --- |
| 9h50 | A Tintinha ainda está livre. Aparece o sino com o horário da reunião e soa uma nota curta. |
| 9h59 | O sino fica preenchido e toca o último lembrete. |
| 10h | Ela coloca os fones, diz “Foco!” e mostra até quando você estará em reunião. O toque de início tem duas notas. |
| Terminou antes? | Toque em **BOOT**, espere “A reunião acabou?” e toque em **BOOT** de novo. Para cancelar, aperte **PWR** ou espere 10 segundos. |

Os lembretes começam desligados. Para receber os dois do exemplo, vá em **Ajustes → Lembretes → Quantidade** e toque duas vezes em **BOOT**. Os horários de 10 e 1 minuto antes já vêm preenchidos. Você pode configurar até cinco lembretes, de 1 a 60 minutos antes, e deixar só o aviso visual. O som de início tem um controle separado.

Em **Reuniões**, você escolhe quais compromissos mudam seu status. Encerrar cedo vale só para aquela ocorrência no crachá. O Google Agenda e os próximos encontros da série ficam intactos. Se outra reunião já estiver em andamento, a Tintinha continua de fones.

<details>
<summary><strong>Por que ela pediu uma recarga? E de onde veio o confete?</strong></summary>

<p align="center">
  <img src="docs/fome.png" width="30%" alt="Tintinha com fome pede para carregar a bateria">
  <img src="docs/sexta.png" width="30%" alt="Tintinha joga confete e comemora a sexta-feira">
  <img src="docs/natal.png" width="30%" alt="Tintinha com gorro de Natal no feriado">
</p>

Com menos de 20% de bateria, ela fica com fome. Na sexta, a partir das 16h, tem confete. Nos feriados, ela se fantasia de acordo com o país do idioma escolhido. Fora do expediente, ela tira uma soneca.

[Veja todos os humores e feriados](SETUP.md#tintinha).

</details>

## Coloque a sua para funcionar

O crachá usa a placa [Waveshare ESP32-S3-ePaper-1.54 V2](https://www.waveshare.com/esp32-s3-epaper-1.54.htm). Uma [integração em Google Apps Script](relay/Code.gs) reúne as agendas pessoal e de trabalho. O relógio da placa acorda o crachá nos horários programados. Depois da sincronização, os lembretes funcionam até sem Wi-Fi.

- **Primeiro uso** — siga o [guia de configuração](SETUP.md) para conectar a agenda e cadastrar o Wi-Fi pelo celular.
- **Crachá já configurado** — abra **Ajustes → Atualizações → Verificar agora** e escolha **Instalar** quando houver uma versão nova.
- **Versão instalada** — aperte **PWR**. A versão aparece ao lado da bateria no topo do **Menu** e também em **Ajustes**.
- **Na porta ou na mesa** — desative **Mostrar títulos** para preservar a privacidade. Quem prefere letras grandes pode escolher o tema **Placa**.

As telas acima saíram do [simulador](test/simulate.sh) com uma agenda fictícia. O GitHub [compila o firmware e roda os testes](.github/workflows/release.yml) antes de publicar cada atualização.
