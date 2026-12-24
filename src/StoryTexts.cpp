/**
 * @file StoryTexts.cpp
 * @brief The rivals' stories, greetings and lines (StoryTexts.h).
 * @author Rene Weller
 */
#include "StoryTexts.h"

#include "Lang.h"

#include <algorithm>
#include <cstring>

namespace evergreen
{

namespace
{

// Rules of the house: warm, funny, down to earth; the joke is on the ball, the tea or the teller, never on the player and
// never on anyone's age, origin or gender. A chapter must be right whether the round was won or lost, and wherever the
// others' stories stand.
const RivalStoryS Stories[] = {
    { "paula",
      "konrad",
      { "Der Zettel mit den ersten Malen", "The list of first times" },
      {
          { "Ich führe eine Liste mit ersten Malen. Erster Ball in der Luft, erster Ball im Wasser, erster Ball, den ich "
            "wiedergefunden habe. Heute kommt dazu: erste Runde mit dir!",
            "I keep a list of first times. First ball in the air, first ball in the water, first ball I ever found again. "
            "Today's entry: first round with you!" },
          { "Auf der Liste fehlt noch ein Par. Konrad sagt, das kommt von selbst, sobald man an Kuchen denkt. Ich habe an "
            "Käsekuchen gedacht und eine Ente überrascht.",
            "The list still needs a par. Konrad says it comes by itself once you think of cake. I thought of cheesecake and "
            "surprised a duck." },
          { "Es ist passiert: Par, ganz allein! Ich habe so laut gejubelt, dass nebenan zwei Leute mitgejubelt haben. Die "
            "kannte ich vorher gar nicht.",
            "It happened: a par, all by myself! I cheered so loudly that two people on the next hole cheered along. I didn't "
            "even know them before." },
          { "Konrad hat mir sein altes Siebener-Eisen geliehen. „Das kennt den Weg“, hat er gesagt. Es kennt vor allem den "
            "Weg ins Rough, aber wir gewöhnen uns aneinander.",
            "Konrad lent me his old seven iron. \"It knows the way,\" he said. Mostly it knows the way into the rough, but we "
            "are getting used to each other." },
          { "Mein Zettel ist voll, auf beiden Seiten. Ich habe einen neuen angefangen, und oben steht: zweite Male. Die "
            "sind nämlich genauso schön.",
            "My list is full, on both sides. I've started a new one, and at the top it says: second times. "
            "They're every bit as good." },
      },
      {
          { "Hallo, ich bin Paula! Wenn ich juble, ist alles gut. Wenn nicht, suche ich gerade.",
            "Hello, I'm Paula! If I'm cheering, all is well. If I'm not, I'm looking for it." },
          { "Da bist du ja! Ich habe neue Bälle dabei, die alten wohnen jetzt im Wald.",
            "There you are! I brought new balls, the old ones live in the woods now." },
          { "Schöne Runde! Ich juble bei dir mit, ja? Allein ist es nur halb so laut.",
            "Have a lovely round! I'll cheer for you too, all right? Alone it's only half as loud." },
      },
      { "Du hast mich {m} geschlagen. Gejubelt habe ich trotzdem, und zwar bei uns beiden!",
        "You beat me {m}. I cheered all the same, and for both of us!" },
      { "Gleichauf! Das kommt sofort auf meine Liste.", "All square! That goes straight onto my list." },
      { "Ich habe dich {m} geschlagen? Ich? Schreibst du mir das bitte auf?",
        "I beat you {m}? Me? Could you write that down for me, please?" },
      { "Und {b}, da bin ich mitgehüpft!", "And {b}, I hopped right along!" },
      { "Du hast das Ding gewonnen! Ich erzähle allen, dass ich dich kenne.",
        "You won the whole thing! I'm telling everyone I know you." } },

    { "konrad",
      "paula",
      { "Der Ball von H. K.", "The ball of H. K." },
      {
          { "Sonntags erst Kuchen, dann Golf. Andersherum habe ich es einmal probiert, da war der Kuchen weg. Seitdem halte "
            "ich mich an die Reihenfolge.",
            "On Sundays it's cake first, then golf. I tried it the other way round once, and the cake was gone. I've kept to "
            "the order ever since." },
          { "In meinem Bag steckt ein Ball, den ich nie schlage. Den habe ich an meinem allerersten Tag gefunden und wollte ihn "
            "zurückgeben. Es hat sich nur nie jemand gemeldet.",
            "There's a ball in my bag that I never play. I found it on my very first day and meant to give it back. Only nobody "
            "ever asked for it." },
          { "Paula wollte wissen, was auf dem alten Ball steht. Ganz klein, unter dem Lehm: „H. K., bitte freundlich "
            "behandeln.“ Vierzig Jahre, und ich habe es nie gelesen.",
            "Paula wanted to know what it says on the old ball. Very small, under the mud: \"H. K., please treat kindly.\" "
            "Forty years, and I had never read it." },
          { "Wer ist H. K.? Ich habe im Clubhaus herumgefragt, und Henrike hat gelacht und Tee eingeschenkt. „Den habe ich "
            "damals am Teich gesucht, bis es dunkel wurde“, sagte sie.",
            "Who is H. K.? I asked around the clubhouse, and Henrike laughed and poured me some tea. \"I looked for that one by "
            "the pond until it got dark,\" she said." },
          { "Henrike wollte den Ball gar nicht wiederhaben. Also liegt er jetzt jeden Sonntag zwischen uns auf der "
            "Kuchenplatte. Freundlich behandelt wird er auch.",
            "Henrike didn't want the ball back at all. So now it sits between us on the cake plate, every Sunday. And it is "
            "treated very kindly." },
      },
      {
          { "Konrad, angenehm. Der Kuchen war schon, jetzt kommt das Vergnügen.",
            "Konrad, pleased to meet you. The cake is done, now for the fun." },
          { "Schön, dass du da bist. Es gab Apfelkuchen, ich bin also milde gestimmt.",
            "Good to see you. There was apple cake, so I'm in a gentle mood." },
          { "Na dann. Langsam anfangen und danach nichts überstürzen.",
            "Well then. Start slowly, and after that, don't rush anything." },
      },
      { "Du hast {m} gewonnen, sauber gespielt. Nächsten Sonntag nehme ich zwei Stück Kuchen vorher.",
        "You won {m}, neatly played. Next Sunday I'll have two slices of cake beforehand." },
      { "Genau gleich. So soll es sein, da geht keiner hungrig heim.",
        "Exactly level. As it should be, nobody goes home hungry." },
      { "Ich habe {m} gewonnen, das waren die Streusel. Beim nächsten Kuchen bekommst du das größere Stück.",
        "I won {m}, that was the crumble topping. You get the bigger slice of the next cake." },
      { "Und {b}! Da habe ich die Gabel weggelegt.", "And {b}! I put my fork down for that." },
      { "Und der Pokal geht an dich. Da passt genau ein Gugelhupf hinein, ich habe gemessen.",
        "And the cup is yours. It fits exactly one ring cake, I measured." } },

    { "imke",
      "theo",
      { "Krümels Fundbüro", "Krümel's lost and found" },
      {
          { "Das ist Krümel, er ist für das hohe Gras zuständig. Ich bin nur für die Bälle da. Er findet, die Arbeit ist "
            "gerecht verteilt.",
            "This is Krümel, he's in charge of the long grass. I'm only here for the balls. He feels the work is fairly "
            "shared." },
          { "Krümel hat heute einen Ball gefunden, und der war nicht von mir. Und dann noch sechs. Ich musste mich siebenmal "
            "entschuldigen, er sich kein einziges Mal.",
            "Krümel found a ball today, and it wasn't mine. Then he found six more. I had to apologise seven times, he didn't "
            "apologise once." },
          { "Wir üben jetzt: Krümel setzt sich neben den Ball und schaut unbeteiligt. Das Hinsetzen klappt. Unbeteiligt "
            "schauen kann er nicht.",
            "We're practising: Krümel sits down next to the ball and looks uninvolved. The sitting works. Looking uninvolved is "
            "beyond him." },
          { "Theo hat Krümel eine eigene Harke gebaut, so lang wie ein Suppenlöffel. Er trägt sie jetzt von Bunker zu Bunker. "
            "Geharkt wird nicht, aber alle fühlen sich beaufsichtigt.",
            "Theo built Krümel a rake of his own, as long as a soup spoon. He carries it from bunker to bunker. No raking gets "
            "done, but everyone feels supervised." },
          { "Am Clubhaus hängt neuerdings ein Schild: „Fundbüro, geöffnet nach Krümel.“ Elf Bälle sind schon wieder bei ihren "
            "Leuten. Er bekommt pro Ball einen Keks, also verlier ruhig mal einen.",
            "There's a new sign on the clubhouse: \"Lost and found, open when Krümel is.\" Eleven balls are back with their "
            "people already. He gets a biscuit per ball, so do lose one now and then." },
      },
      {
          { "Ich bin Imke, das da unten ist Krümel. Er hat dich schon für gut befunden.",
            "I'm Imke, and that down there is Krümel. He has already approved of you." },
          { "Krümel hat dich von Weitem erkannt. Also, deine Schuhe.",
            "Krümel recognised you from afar. Well, your shoes." },
          { "Wir sind so weit. Krümel hat nur noch einen Termin am Gebüsch.",
            "We're ready. Krümel just has one more appointment at the bush." },
      },
      { "Du hast mich {m} geschlagen. Krümel überlegt, ob er mit zu dir geht.",
        "You beat me {m}. Krümel is wondering whether to go home with you." },
      { "Gleichstand! Krümel findet, damit steht jedem ein Keks zu.",
        "All square! Krümel thinks that means a biscuit for everyone." },
      { "Ich habe {m} gewonnen, aber Krümel lag die ganze Zeit bei deinem Bag. Das ist mehr wert.",
        "I won {m}, but Krümel lay next to your bag the whole time. That's worth more." },
      { "Und {b}! Da hat der ganze Dackel gewedelt.", "And {b}! The whole dachshund wagged." },
      { "Der Pokal gehört dir! Krümel würde ihn gern vergraben, nur zur Sicherheit.",
        "The cup is yours! Krümel would like to bury it, just to be safe." } },

    { "fiete",
      "bo",
      { "Halbe Kraft", "Half power" },
      {
          { "Mein Plan für heute war: weit. Mehr stand nicht auf dem Plan. Man soll sich ja nicht verzetteln.",
            "My plan for today was: far. There was nothing else on the plan. One shouldn't spread oneself too thin." },
          { "Bo hat mir einen Tipp gegeben: mit halber Kraft schlagen. Ich habe gefragt, mit welcher Hälfte. Da hat er lange "
            "überlegt.",
            "Bo gave me a tip: swing with half the power. I asked which half. He thought about that for a long time." },
          { "Halbe Kraft, ganzer Treffer! Der Ball lag mitten auf dem Fairway, und ich bin erst daran vorbeigelaufen. Da suche "
            "ich ja sonst nie.",
            "Half power, full hit! The ball lay in the middle of the fairway, and I walked right past it. I never look there, "
            "you see." },
          { "Ich übe zu Hause mit einem Eierkarton, zehn Fächer, zehn Bälle. Sechs landen drin. Die anderen vier bringt mir "
            "abends der Nachbar zurück, wir verstehen uns prächtig.",
            "I practise at home with an egg box, ten cups, ten balls. Six go in. My neighbour brings the other four back in the "
            "evening, we get on splendidly." },
          { "Bo und ich haben getauscht: Er hat einmal voll draufgehauen, ich habe einmal gestreichelt. Seinen Ball suchen wir "
            "noch. Meiner lag einen Schritt neben der Fahne, und ich erzähle es wirklich jedem.",
            "Bo and I swapped: he gave it everything once, and I stroked one. We're still looking for his ball. Mine lay a step "
            "from the flag, and I'm telling absolutely everyone." },
      },
      {
          { "Fiete! Tritt ruhig einen Schritt zurück, ich hole gleich aus.",
            "I'm Fiete! You may want to take a step back, I'm about to swing." },
          { "Heute schlage ich vernünftig. Höchstens ab und zu mal nicht.",
            "Today I'll swing sensibly. Except now and then, perhaps." },
          { "Moin! Ich habe gut gefrühstückt, der Ball weiß Bescheid.",
            "Morning! I had a proper breakfast, and the ball has been told." },
      },
      { "Du hast mich {m} geschlagen. Aber weit war ich, das musst du zugeben!",
        "You beat me {m}. But I did hit it far, you have to admit!" },
      { "Unentschieden! Ich war öfter weit, du öfter geradeaus. Passt doch.",
        "A tie! I was long more often, you were straight more often. Fair enough." },
      { "Ich habe {m} gewonnen! Ich bin genauso überrascht wie die Bäume.",
        "I won {m}! I'm just as surprised as the trees are." },
      { "Und {b} von dir, den Trick musst du mir mal zeigen.", "And {b} from you, you must show me that trick." },
      { "Du hast gewonnen! Komm, ich trage den Pokal. Vorsichtig, versprochen.",
        "You won! Come on, I'll carry the cup. Carefully, I promise." } },

    { "henrike",
      "ilse",
      { "Tee Nummer achtzehn", "Tea number eighteen" },
      {
          { "Meine Thermoskanne reicht genau für eine Runde: neun Becher für mich, neun für alle, die einen brauchen. Sag "
            "einfach Bescheid. Du siehst mir nach Pfefferminz aus.",
            "My flask lasts exactly one round: nine cups for me, nine for anyone who needs one. Just say the word. You look like "
            "a peppermint person to me." },
          { "Jeden Herbst erfinde ich einen Tee und benenne ihn nach einem Loch. „Bunker links“ war etwas trocken. „Dogleg“ "
            "schmeckt erst nach gar nichts und kommt dann um die Ecke.",
            "Every autumn I invent a tea and name it after a hole. \"Bunker left\" was a little dry. \"Dogleg\" tastes of "
            "nothing at first and then comes round the corner." },
          { "Ilse hat gehört, wie ich meine Kanne aufschraube: ein tiefes G. Seitdem pfeift sie beim Putten in G-Dur. Ich "
            "schraube jetzt mit Verantwortung.",
            "Ilse heard me unscrew my flask: a low G. Ever since, she whistles in G major when she putts. I now unscrew with a "
            "sense of responsibility." },
          { "Neulich stand meine Kanne noch am Zehnten, und ich war schon am Vierzehnten. Vier Leute haben sie mir "
            "nachgetragen, jeder ein Stück. Da habe ich gern vier Becher ausgeschenkt.",
            "The other day my flask was still at the tenth, and I was at the fourteenth already. Four people carried it after me, "
            "each a bit of the way. I was glad to pour four cups." },
          { "Der neue Tee ist fertig: Minze, Apfel und ein Löffel von Jaspers Honig. Er heißt „Achtzehn“, weil man danach noch "
            "sitzen bleibt. Auf einem Becher steht dein Name.",
            "The new tea is ready: mint, apple and a spoonful of Jasper's honey. It's called \"Eighteen\", because you stay "
            "sitting a while after it. One of the cups has your name on it." },
      },
      {
          { "Henrike, guten Tag. Tee ist in der Kanne, Zeit haben wir auch.",
            "Henrike, good day to you. There's tea in the flask, and we've got time." },
          { "Da bist du ja. Heute ist Kräutermischung dran, die beruhigt den Rückschwung.",
            "There you are. It's the herbal blend today, it calms the backswing." },
          { "Schönes Spiel! Und wenn es klemmt: erst trinken, dann schlagen.",
            "Play well! And if you get stuck: sip first, then swing." },
      },
      { "Du hast {m} gewonnen, und zwar verdient. Ich schenke dir nach, keine Widerrede.",
        "You won {m}, and you earned it. I'm topping up your cup, no arguments." },
      { "Gleichauf, das ist mir das Liebste. Da reicht die Kanne für beide.",
        "All square, my favourite result. The flask will do for both of us." },
      { "Ich habe {m} gewonnen, aber du hast mich beschäftigt. Der Tee ist darüber kalt geworden.",
        "I won {m}, but you kept me busy. My tea went cold over it." },
      { "Und {b}, sehr ordentlich. Ich habe mit dem Becher applaudiert.",
        "And {b}, very tidy. I applauded with my cup." },
      { "Der Pokal steht dir gut. Stell ihn nicht zu hoch, sonst siehst du ihn ja nie.",
        "The cup suits you. Don't put it too high up, or you'll never see it." } },

    { "jasper",
      "anouk",
      { "Das Glas mit deinem Namen", "The jar with your name" },
      {
          { "Meine Bienen wohnen im Kirschgarten, gleich hinter den Bäumen. Wenn du dort einen Ball suchst: nicht wedeln, "
            "freundlich grüßen. Das hilft übrigens fast überall.",
            "My bees live in the cherry orchard, just behind the trees. If you look for a ball there: don't wave your arms, say a "
            "friendly hello. That helps nearly everywhere, by the way." },
          { "Golf und Imkern sind dasselbe: ruhige Hände, breiter Hut, und wer hektisch wird, merkt es sofort. Nur bleibt beim "
            "Golf weniger am Löffel hängen.",
            "Golf and beekeeping are the same thing: calm hands, a wide hat, and if you get hectic, you notice right away. Only "
            "there's less left on the spoon after golf." },
          { "Anouk hat gelacht, und zwei Völker sind gleichzeitig losgeflogen. Erschrocken waren sie nicht. Ich glaube, sie "
            "wollten wissen, was so lustig war.",
            "Anouk laughed, and two hives took off at once. They weren't frightened. I think they wanted to know what was so "
            "funny." },
          { "Eine Königin ist umgezogen, ausgerechnet ins Vogelhaus am Abschlag. Ich habe die Gruppe hinter mir vorgelassen, und "
            "die danach auch. Am Ende saßen wir alle davor und haben zugeschaut.",
            "A queen moved house, into the birdhouse by the tee of all places. I let the group behind me through, and the next one "
            "too. In the end we all sat in front of it and watched." },
          { "Das ist das erste Glas der neuen Ernte, und da steht dein Name drauf. Fleißig waren sie, während wir Bälle gesucht "
            "haben. Aufs Brot damit, nicht auf den Schlägergriff; frag Matteo, warum.",
            "This is the first jar of the new harvest, and it has your name on it. They worked hard while we were looking for "
            "balls. It goes on bread, not on the grip of your club; ask Matteo why." },
      },
      {
          { "Jasper mein Name. Falls es summt: Das bin ich, ich freue mich.",
            "Jasper's the name. If you hear humming: that's me, I'm happy." },
          { "Guten Flug wünsche ich! So sagt man das bei uns am Bienenstock.",
            "Have a good flight! That's how we say it at the beehive." },
          { "Ruhig atmen, weit ausholen. Das habe ich von den Bienen, bis auf das Ausholen.",
            "Breathe calmly, take a big backswing. I learnt that from the bees, except for the backswing." },
      },
      { "Du hast {m} gewonnen, fleißig wie ein ganzes Volk. Meine Anerkennung!",
        "You won {m}, busy as a whole hive. My compliments!" },
      { "Gleichstand. Am Bienenstock nennt man das einen guten Tag.",
        "All square. At the beehive we call that a good day." },
      { "Ich habe {m} gewonnen, das war eine süße Runde. Zum Ausgleich gibt es Honig.",
        "I won {m}, that was a sweet round. There's honey to make up for it." },
      { "Und {b}! So etwas spricht sich herum, sogar im Stock.", "And {b}! Word gets around, even in the hive." },
      { "Heute dreht sich der ganze Stock um dich. Glückwunsch zum Pokal!",
        "The whole hive revolves around you today. Congratulations on the cup!" } },

    { "wiebke",
      "smilla",
      { "Die Ente namens Par", "The duck called Par" },
      {
          { "Am Silbersee wohnen vierzehn Enten, und ich kenne sie alle. Die mit dem Knick im Bürzel heißt Par, weil sie immer "
            "genau da ist, wo sie sein soll. Haferflocken mag sie, Brot nicht.",
            "Fourteen ducks live on the Silver Lake, and I know them all. The one with the bent tail is called Par, because she's "
            "always exactly where she should be. She likes oats, not bread." },
          { "Par hat mir beim Putten zugeschaut. Vorbei, leider. Sie hat den Kopf schief gelegt, und da habe ich es auch "
            "gesehen: Es ging nach links.",
            "Par watched me putt. A miss, sadly. She tilted her head, and then I saw it too: it broke to the left." },
          { "Smilla und ich teilen uns den See: Sie bekommt den Morgen mit dem Reiher, ich den Abend mit den Enten. Mittags "
            "treffen wir uns auf der Bank und machen Übergabe.",
            "Smilla and I share the lake: she gets the morning with the heron, I get the evening with the ducks. At noon we meet "
            "on the bench and hand over." },
          { "Par war drei Tage weg. Ich habe jedes Schilfrohr einzeln umgedreht und dabei zwanzig Bälle gefunden, aber keine "
            "Ente. Heute saß sie am Siebzehnten und tat sehr beschäftigt.",
            "Par was gone for three days. I turned over every single reed and found twenty balls, but no duck. Today she sat by "
            "the seventeenth, looking very busy." },
          { "Sie hat gebrütet! Sechs Küken, im hohen Gras, wo nie jemand hinschlägt, außer mir. Den Ball habe ich liegen lassen "
            "und mir sechs Namen überlegt; Birdie war sofort vergeben.",
            "She had been nesting! Six ducklings, in the long grass where nobody ever hits it, except me. I left the ball there "
            "and thought up six names; Birdie went straight away." },
      },
      {
          { "Ich bin Wiebke. Wenn mir eine Ente folgt, gehört sie zu mir.",
            "I'm Wiebke. If a duck is following me, she's with me." },
          { "Haferflocken in der linken Tasche, Tees in der rechten. Meistens jedenfalls.",
            "Oats in the left pocket, tees in the right. Most days, anyway." },
          { "Mal sehen, wie es heute läuft. Gestern Ente, heute vielleicht Schwan!",
            "Let's see how it goes today. A duck yesterday, a swan today, perhaps!" },
      },
      { "Du hast mich {m} geschlagen. Bei mir war heute wohl wieder Tauchen dran.",
        "You beat me {m}. It must have been my day for diving again." },
      { "Gleichauf, wie zwei Enten auf dem Weg zum Wasser. Da drängelt keine.",
        "All square, like two ducks on the way to the water. No pushing there." },
      { "Ich habe {m} gewonnen, und ich weiß selbst nicht genau, wie. Morgen ist es bestimmt wieder andersherum.",
        "I won {m}, and I'm not quite sure how. Tomorrow it'll surely be the other way round again." },
      { "Und {b}! Das erzähle ich nachher am See.", "And {b}! I'll tell them at the lake later." },
      { "Der Pokal gehört dir! Ich schnattere es überall herum, verlass dich drauf.",
        "The cup is yours! I'll quack it all over the place, count on it." } },

    { "matteo",
      "kalle",
      { "Der Chip über den Teekessel", "The chip over the kettle" },
      {
          { "Habe ich dir schon von meinem Chip über den Teekessel erzählt? Nein? Dann setz dich: Es war windig, der Kessel "
            "pfiff, und ich hatte nur einen Versuch.",
            "Have I told you about my chip over the kettle yet? No? Then sit down: it was windy, the kettle was whistling, and I "
            "had only the one try." },
          { "Kalle glaubt mir die Sache mit dem Teekessel nicht. Letzte Woche sei es noch eine Tasse gewesen, sagt er. Die "
            "Geschichte ist eben gewachsen, sie bekommt ja auch viel Zuwendung.",
            "Kalle doesn't believe me about the kettle. Last week it was only a cup, he says. Well, the story has grown, it does "
            "get a lot of care." },
          { "Also gut, Kalle hat einen Kessel aufs Übungsgrün gestellt, mit Publikum. Neunmal dagegen, einmal genau auf den "
            "Deckel. Der Ton war wunderschön, sagt Ilse.",
            "All right, so Kalle put a kettle on the practice green, with an audience. Nine times against it, once right on the "
            "lid. The note was beautiful, says Ilse." },
          { "Ich habe Honig auf den Griff getan, für mehr Gefühl. Danach hatte ich den Schläger bis zum Abend in der Hand. Wir "
            "haben zusammen gegessen, er war ein ruhiger Gast.",
            "I put honey on the grip, for a better feel. After that I had the club in my hand until evening. We had dinner "
            "together, it was a quiet guest." },
          { "Gestern Abend, keiner mehr da, Kessel aufgestellt, Chip: drüber und direkt ins Loch. Niemand hat es gesehen. Und "
            "das Schlimme ist, diesmal stimmt es!",
            "Last night, nobody left, kettle in place, chip: over it and straight into the hole. Nobody saw it. And the worst "
            "part is, this time it's true!" },
      },
      {
          { "Matteo. Du hast sicher schon von mir gehört, ich erzähle ja genug.",
            "I'm Matteo. You'll have heard of me, I certainly talk enough." },
          { "Da bist du! Wo waren wir stehen geblieben? Ach, ich fange einfach von vorn an.",
            "There you are! Where did we leave off? Oh, I'll just start from the beginning." },
          { "Das wird eine Runde, von der man noch lange spricht. Also ich.",
            "This will be a round people talk about for ages. Well, I will." },
      },
      { "Du hast {m} gewonnen. In meiner Fassung wird es knapper, ich hoffe, das ist in Ordnung.",
        "You won {m}. In my version it gets closer, I hope that's all right." },
      { "Unentschieden! Daraus mache ich mindestens drei Abende.",
        "A tie! I'll get at least three evenings out of that." },
      { "Ich habe {m} gewonnen! Keine Sorge, in meiner Geschichte spielst du großartig.",
        "I won {m}! Don't worry, you play brilliantly in my story." },
      { "Und {b} von dir! Da brauche ich nichts dazuzuerfinden.",
        "And {b} from you! I won't have to make anything up." },
      { "Du hast den Pokal, ich habe die Geschichte. Ich finde, wir haben beide gewonnen.",
        "You've got the cup, I've got the story. I'd say we both won." } },

    { "greta",
      "marlene",
      { "Seite zweiundachtzig", "Page eighty-two" },
      {
          { "Ein Grün liest man von hinten. Erst schaut man das Loch an, dann fragt man sich, wie es so weit kommen konnte. Wie "
            "beim Krimi, nur mit Tau.",
            "You read a green from the back. First you look at the hole, then you ask yourself how it could come to this. Like a "
            "detective story, only with dew." },
          { "Ich habe immer ein Buch aus der Bücherei im Bag und lese an jedem Abschlag eine Seite. Auf einem Par 5 schaffe ich "
            "zwei. Nach dem Sand zwischen den Seiten fragt dort keiner mehr.",
            "I always have a library book in my bag and read a page on every tee. On a par 5 I manage two. Nobody there asks about "
            "the sand between the pages any more." },
          { "In meinem Buch lag ein fremder Zettel: „Seite 82 unbedingt langsam lesen.“ Da war ich erst auf Seite 40. So geduldig "
            "habe ich noch nie gespielt.",
            "There was a stranger's note in my book: \"Read page 82 slowly, whatever you do.\" I was only on page 40. I've never "
            "played so patiently." },
          { "Seite 82 war wirklich schön. Ich habe einen Zettel dazugelegt: „Stimmt, und Seite 117?“ Heute lag eine Antwort drin, "
            "und die Handschrift kenne ich von den Scorekarten: Marlene!",
            "Page 82 really was lovely. I put in a note of my own: \"True, and page 117?\" Today there was an answer, and I know "
            "that handwriting from the scorecards: Marlene!" },
          { "Marlene und ich schreiben uns jetzt durch die halbe Bücherei. Wir könnten auch einfach reden, wir sehen uns ja "
            "dauernd. Aber dann wüsste man gleich, wie es ausgeht.",
            "Marlene and I are writing our way through half the library now. We could simply talk, we see each other all the time. "
            "But then we'd know right away how it ends." },
      },
      {
          { "Greta, hallo. Ich bin gleich so weit, nur noch diese Seite.",
            "I'm Greta, hello. Be right with you, just this page." },
          { "Schön, eine Fortsetzung! Das letzte Kapitel mit dir war gut.",
            "How nice, a sequel! The last chapter with you was a good one." },
          { "Neue Runde, neues Buch. Mal sehen, wer es heute schreibt.",
            "New round, new book. Let's see who writes it today." },
      },
      { "Du hast {m} gewonnen. Ich habe es kommen sehen und trotzdem gern zu Ende gelesen.",
        "You won {m}. I saw it coming and still enjoyed reading to the end." },
      { "Ein offenes Ende! Das mag nicht jeder, ich schon.", "An open ending! Not everyone likes them, but I do." },
      { "Ich habe {m} gewonnen. Ein paar Stellen von dir lese ich aber noch mal.",
        "I won {m}. But I'll be rereading a few of your passages." },
      { "Und {b}, das unterstreiche ich mir.", "And {b}, I'm underlining that." },
      { "Ein Pokal auf der letzten Seite. So schließt man gern ein Buch.",
        "A cup on the last page. That's how you like to close a book." } },

    { "bo",
      "fiete",
      { "Festhalten, bitte", "Hold on, please" },
      {
          { "Meine Bälle fliegen weit, aber ich sage ihnen vorher Bescheid. Ein kurzes „Festhalten, bitte“. Man möchte ja auch "
            "selbst nicht ohne Vorwarnung los.",
            "My balls fly a long way, but I do warn them first. A quick \"hold on, please\". You wouldn't want to set off without "
            "notice either." },
          { "Ich habe einen Igel vom Fairway getragen. Zusammengerollt hatte er genau die Form, nur mehr Stacheln. Seitdem schaue "
            "ich vor jedem Schlag zweimal hin.",
            "I carried a hedgehog off the fairway. Rolled up, it was just the right shape, only spikier. Since then I look twice "
            "before every shot." },
          { "Fiete wollte wissen, wie man weit schlägt. Ich habe gesagt: Stell dir vor, der Ball will nach Hause. Er hat gefragt, "
            "wo der wohnt, und darüber denke ich seitdem nach.",
            "Fiete wanted to know how to hit it far. I said: imagine the ball wants to go home. He asked where it lives, and I've "
            "been thinking about that ever since." },
          { "Ich stricke, das beruhigt vor kurzen Putts. Schlägerhauben, zwei rechts, zwei links. Kalle hat eine mit Bommel und "
            "schwört, dass sein Driver seitdem besser schläft.",
            "I knit, it's calming before short putts. Head covers, knit two, purl two. Kalle has one with a bobble and swears his "
            "driver has slept better ever since." },
          { "Für dich habe ich auch eine gestrickt. Sie ist etwas groß geworden, eigentlich ist es eine Mütze. Such es dir aus: "
            "Einer von euch hat es jetzt warm, du oder dein Driver.",
            "I knitted one for you too. It came out a bit large, really it's a hat. Take your pick: one of you will be warm now, "
            "you or your driver." },
      },
      {
          { "Hallo, ich bin Bo. Wenn ich dir in der Sonne stehe, sag einfach Bescheid.",
            "Hello, I'm Bo. If I'm standing in your sun, just say so." },
          { "Schön, dich zu sehen. Ich habe zwei Brote dabei, eins ist für dich.",
            "Good to see you. I brought two sandwiches, one of them is yours." },
          { "Viel Glück! Und dem Ball auch, der hat ja die Arbeit.",
            "Good luck! And to the ball as well, it does the work." },
      },
      { "Du hast {m} gewonnen. Das freut mich richtig, ehrlich.",
        "You won {m}. I'm really pleased for you, honestly." },
      { "Gleichauf. Dann teilen wir uns auch das letzte Brot gerecht.",
        "All square. Then we'll share the last sandwich fairly, too." },
      { "Ich habe {m} gewonnen, entschuldige bitte. Dein Schwung war aber der schönere.",
        "I won {m}, do forgive me. Yours was the prettier swing, though." },
      { "Und {b}! Ich habe gejubelt, so leise ich konnte.", "And {b}! I cheered as quietly as I could." },
      { "Du hast gewonnen! Darf ich dich hochheben? Nur ganz kurz.",
        "You won! May I lift you up? Only for a moment." } },

    { "ilse",
      "henrike",
      { "Das Lied ohne Worte", "The tune without words" },
      {
          { "Ich pfeife beim Putten, das stört hoffentlich nicht. Kurze Putts sind Volkslieder, lange sind Opern. Bei drei Putts "
            "gibt es eine Pause mit Getränken.",
            "I whistle when I putt, I hope you don't mind. Short putts are folk songs, long ones are operas. A three-putt comes "
            "with an interval and drinks." },
          { "In meinem Lied gibt es eine Stelle, da fällt der Ball. Fällt er nicht, pfeife ich weiter, bis er es tut. Gestern hatte "
            "es elf Strophen.",
            "There's a spot in my tune where the ball drops. If it doesn't, I keep whistling until it does. Yesterday it had eleven "
            "verses." },
          { "Mein Lied hat gar keinen Text. Ich habe es von meiner Tante, und die hatte es von einem Teekessel. Henrike hat an "
            "ihrer Kanne gelauscht und meint, das kann stimmen.",
            "My tune has no words at all. I got it from my aunt, and she got it from a kettle. Henrike listened to her flask and "
            "thinks that may well be true." },
          { "Auf der Fahne saß eine Amsel und hat mein Lied gepfiffen. Nur den Schluss hat sie geändert. Er ist besser so, ich "
            "habe ihn übernommen.",
            "A blackbird sat on the flag and whistled my tune. It only changed the ending. It's better that way, I've adopted "
            "it." },
          { "Am letzten Grün haben heute drei Leute mitgepfiffen, ohne es zu merken. Keiner hat etwas gesagt. Der Putt ist "
            "gefallen, genau an der Stelle.",
            "On the last green today, three people whistled along without noticing. Nobody said a word. The putt dropped, right at "
            "that spot." },
      },
      {
          { "Ich bin Ilse. Wenn du ein Lied hörst, stehe ich auf dem Grün.",
            "I'm Ilse. If you hear a tune, I'm on the green." },
          { "Guten Tag! Hast du einen Musikwunsch für die Putts?", "Good day! Any requests for the putts?" },
          { "Heute ist mir nach Walzer. Eins, zwei, drei, und bitte schon bei zwei drin!",
            "I feel like a waltz today. One, two, three, and in the hole by two, please!" },
      },
      { "Du hast {m} gewonnen. Heute pfeife ich deine Melodie.", "You won {m}. Today I'm whistling your tune." },
      { "Gleichauf, also zweistimmig. Das klingt sowieso am besten.",
        "All square, so it's a duet. They sound best anyway." },
      { "Ich habe {m} gewonnen, mit allen Strophen. Beim nächsten Mal gibst du den Ton an.",
        "I won {m}, with all the verses. Next time you set the tune." },
      { "Und {b}! Das war das hohe C.", "And {b}! That was the high C." },
      { "Für deinen Pokal pfeife ich einen Tusch. Vorsicht, der ist laut.",
        "I'm whistling a fanfare for your cup. Careful, it's a loud one." } },

    { "kalle",
      "matteo",
      { "Post aus dem Bunker", "Mail from the bunker" },
      {
          { "Bei mir gibt es zwei Wetterlagen: Birdie und Bunker. Dazwischen ist wenig los. Langweilig war es dafür noch nie.",
            "With me there are two kinds of weather: birdie and bunker. Not much happens in between. But it has never been "
            "dull." },
          { "Ich kenne inzwischen jeden Bunker der Tour persönlich. Die am Dünenkamm sind tief, aber ehrlich. Die in Lindenhain "
            "tun nur so freundlich.",
            "I know every bunker on the tour in person by now. The ones at Dune Ridge are deep but honest. The ones at Lindenhain "
            "only pretend to be friendly." },
          { "Matteo hat mir gezeigt, wie man aus dem Sand kommt: durchschwingen und dabei etwas Schönes erzählen. Das Erzählen hat "
            "vierzig Minuten gedauert. Der Schlag war gut.",
            "Matteo showed me how to get out of the sand: swing through, and tell a nice story while you do. The story took forty "
            "minutes. The shot was good." },
          { "Im Bunker lag ein Zettel: „War auch hier, halb so wild.“ Ich habe ihn liegen lassen und „Danke“ "
            "daruntergeschrieben.",
            "There was a note in the bunker: \"Been here too, it's not so bad.\" I left it there and wrote \"thanks\" "
            "underneath." },
          { "Drei Runden ohne Bunker, da hat er mir direkt gefehlt. Also bin ich nach dem letzten Loch hinein, einfach so, und habe "
            "ihn schön geharkt. Sechs Zettel lagen da, und jeder in einer anderen Schrift.",
            "Three rounds without a bunker, and I actually missed it. So after the last hole I stepped in, just like that, and "
            "raked it nicely. Six notes lay there, each in a different hand." },
      },
      {
          { "Kalle! Ich nehme die Harke gleich mit, das spart Wege.",
            "I'm Kalle! I'll bring the rake along, it saves a trip." },
          { "Birdie oder Bunker? Frag nicht mich, ich bin selbst gespannt.",
            "Birdie or bunker? Don't ask me, I'm curious myself." },
          { "Da bist du ja. Ich habe gerade einen Lauf, seit ungefähr zehn Minuten.",
            "There you are. I'm on a streak, for about ten minutes now." },
      },
      { "Du hast {m} gewonnen. Dafür war ich öfter am Strand, das zählt auch was.",
        "You won {m}. But I spent more time at the beach, that counts for something." },
      { "Gleichstand, nach so einem Zickzack! Das glaubt uns keiner.",
        "All square, after a zigzag like that! Nobody will believe us." },
      { "Ich habe {m} gewonnen! Die Bunker hatten heute wohl geschlossen.",
        "I won {m}! The bunkers must have been closed today." },
      { "Und {b}! So macht man das, habe ich gehört.", "And {b}! That's how it's done, I've heard." },
      { "Pokal für dich! Den stellen wir hin, wo man ihn sieht, bloß nicht in den Sand.",
        "The cup is yours! We'll put it where people can see it, just not in the sand." } },

    { "marlene",
      "greta",
      { "Petersilie im Pokal", "Parsley in the cup" },
      {
          { "Acht Plätze, acht Pokale, und in sieben davon wachsen Kräuter. Im achten war die Petersilie beleidigt. Pokale muss "
            "man gießen, sonst werden sie nur alt.",
            "Eight courses, eight cups, and herbs grow in seven of them. In the eighth the parsley took offence. You have to water "
            "cups, or they only get old." },
          { "Manchmal fragt mich jemand nach meinem Geheimnis. Dann sage ich: Frühstück. Alle schreiben es auf, als wäre es ein "
            "Trick.",
            "Sometimes people ask me for my secret. I tell them: breakfast. They all write it down as if it were a trick." },
          { "Greta wollte wissen, wann ich zuletzt verloren habe. Das wusste ich genau: Donnerstag, beim Kartenspielen, gegen sie. "
            "Beim Golf merke ich mir so etwas nicht.",
            "Greta wanted to know when I last lost. I knew exactly: Thursday, at cards, against her. With golf I don't keep track "
            "of such things." },
          { "Ich habe eine Runde ohne Zählen gespielt, einfach so. Am Ende habe ich doch nachgerechnet. Es waren zwei Rehe, ein "
            "Regenbogen und ein sehr gutes Butterbrot.",
            "I played a round without counting, just because. In the end I did add it up. It came to two deer, one rainbow and a "
            "very good sandwich." },
          { "Der achte Pokal hat einen neuen Bewohner: einen Kirschkern aus dem Kirschgarten. In zehn Jahren können wir darunter "
            "sitzen. Ich bringe das Frühstück mit, du die Geschichten.",
            "The eighth cup has a new tenant: a cherry stone from the cherry orchard. In ten years we can sit under it. I'll bring "
            "breakfast, you bring the stories." },
      },
      {
          { "Marlene, freut mich sehr. Du spielst gern, habe ich gehört, und das ist das Wichtigste.",
            "Marlene, a pleasure to meet you. I hear you love to play, and that's what matters most." },
          { "Schön, dass wir uns wieder treffen. Hast du gut gefrühstückt?",
            "How nice to meet again. Did you have a good breakfast?" },
          { "Ich wünsche dir eine schöne Runde. Und zwar die ganze, nicht nur die Karte.",
            "I wish you a lovely round. All of it, I mean, not just the card." },
      },
      { "Du hast {m} gewonnen. Das war schön anzusehen, und ich hatte den besten Platz.",
        "You won {m}. It was a joy to watch, and I had the best seat." },
      { "Gleichauf. Schöner kann eine Runde eigentlich nicht ausgehen.",
        "All square. A round can hardly end more nicely than that." },
      { "Ich habe {m} gewonnen, und Freude hatten wir beide. Bis zum nächsten Frühstück!",
        "I won {m}, and we both enjoyed it. See you at the next breakfast!" },
      { "Und {b}. Darauf gehört ein gutes Butterbrot.", "And {b}. That calls for a good sandwich." },
      { "Herzlichen Glückwunsch zum Pokal! Petersilie wächst darin sehr ordentlich.",
        "Warm congratulations on the cup! Parsley does very nicely in it." } },

    { "anouk",
      "jasper",
      { "Das Nebelhorn der Tour", "The tour's foghorn" },
      {
          { "Mein Lachen hört man bis zum nächsten Abschlag, das hat mal jemand gemessen. 212 Meter, mit Rückenwind! Mein Driver "
            "war kurz eingeschnappt.",
            "You can hear my laugh all the way to the next tee, someone measured it once. 212 metres, with a tailwind! My driver "
            "sulked for a while." },
          { "Eine Zeit lang habe ich leise gelacht, aus Rücksicht. Dann hat mich jemand gefragt, ob ich Zahnschmerzen habe. Seitdem "
            "lache ich wieder, wie es kommt.",
            "For a while I laughed quietly, out of consideration. Then someone asked if I had a toothache. Since then I laugh the "
            "way it comes." },
          { "Jasper behauptet, seine Bienen kommen, wenn ich lache. Ich habe es mit einem sehr alten Witz ausprobiert. Eine kam, "
            "aber die kannte ihn schon.",
            "Jasper claims his bees come when I laugh. I tried it with a very old joke. One came, but she'd heard it before." },
          { "Neulich sah man vor lauter Nebel die Fahne nicht. Also habe ich mich aufs Grün gestellt und gelacht, und alle haben in "
            "meine Richtung gespielt. Vier Bälle auf dem Grün, einer in meiner Kapuze!",
            "The other day the fog was so thick you couldn't see the flag. So I stood on the green and laughed, and everyone played "
            "towards me. Four balls on the green, one in my hood!" },
          { "Jetzt wollen sie mich als Nebelhorn der Tour anmelden, mit Ausweis und Weste. Ich habe so gelacht, dass der Antrag vom "
            "Tisch geflogen ist. Das gilt als bestandene Prüfung.",
            "Now they want to register me as the tour's official foghorn, with a badge and a vest. I laughed so hard that the form "
            "flew off the table. That counts as passing the test." },
      },
      {
          { "Anouk! Wenn es knallt, war es mein Driver. Wenn es danach laut wird, war ich es.",
            "I'm Anouk! If there's a bang, it was my driver. If it gets loud after that, it was me." },
          { "Da ist ja mein Lieblingspublikum! Ich habe drei neue Witze dabei.",
            "There's my favourite audience! I've brought three new jokes." },
          { "Los geht's! Wer zuletzt lacht, dem haben sie den Witz erklärt.",
            "Off we go! Whoever laughs last had the joke explained to them." },
      },
      { "Du hast {m} gewonnen, ich habe am lautesten gelacht. Das nenne ich fair geteilt!",
        "You won {m}, I laughed the loudest. That's what I call fair shares!" },
      { "Unentschieden! Dann müssen wir wohl noch mal, so ein Pech aber auch.",
        "A tie! So we'll just have to play again, what terrible luck." },
      { "Ich habe {m} gewonnen, und du lachst trotzdem mit. Das zählt doppelt!",
        "I won {m}, and you're laughing along anyway. That counts double!" },
      { "Und {b}! Hast du mich gehört? Alle haben mich gehört.", "And {b}! Did you hear me? Everybody heard me." },
      { "Du hast den Pokal! Ich lache jetzt einmal quer über den Platz, halt dich fest.",
        "You've got the cup! I'm going to laugh right across the course now, hold on tight." } },

    { "theo",
      "imke",
      { "Streifen im Fairway", "Stripes in the fairway" },
      {
          { "Vorsicht, du stehst auf Gisela. Das ist ein besonders zäher Halm, den habe ich selbst gesät. Keine Sorge, sie nimmt es "
            "nicht persönlich.",
            "Careful, you're standing on Gisela. She's a particularly tough blade, I sowed her myself. Don't worry, she won't take "
            "it personally." },
          { "Ich mähe nicht mehr, ich schaue nur noch. Das ist schwerer, als man denkt. Gestern hatte ich die Hände fest in den "
            "Taschen und habe trotzdem drei Pitchmarken ausgebessert.",
            "I don't mow any more, I only look. That's harder than you'd think. Yesterday I kept my hands firmly in my pockets and "
            "still repaired three pitch marks." },
          { "Imkes Dackel hat am Vierten ein Loch gegraben, kreisrund und genau richtig tief. Ich habe nachgemessen. Mit so "
            "jemandem hätte ich gern gearbeitet.",
            "Imke's dachshund dug a hole at the fourth, perfectly round and exactly deep enough. I measured it. I'd have liked to "
            "work with someone like that." },
          { "Auf dem Mäher sitzt jetzt jemand Neues, und die Streifen werden ein bisschen schief. Ich wollte schon etwas sagen. Dann "
            "habe ich es vom Hügel aus gesehen: Es ist ein Kleeblatt.",
            "There's someone new on the mower, and the stripes come out a little crooked. I was about to say something. Then I saw "
            "it from the hill: it's a four-leaf clover." },
          { "Ich durfte auf dem Mäher mitfahren, eine ganze Bahn lang. Geredet haben wir nicht, es war ja laut. Auf dem letzten "
            "Stück habe ich das Lenkrad bekommen.",
            "I got to ride along on the mower, for one whole fairway. We didn't talk, it was too loud for that. For the last "
            "stretch I was given the wheel." },
      },
      {
          { "Theo. Geh ruhig über den Rasen, dafür ist er da. Nur bei Gisela bitte außen herum.",
            "I'm Theo. Do walk on the grass, that's what it's for. Just go round Gisela, please." },
          { "Ich war heute schon früh hier, nur mal schauen. Das Gras hat gut geschlafen.",
            "I was here early today, just to look. The grass slept well." },
          { "Dann wollen wir mal. Divots zurücklegen, der Rest ergibt sich.",
            "Right, let's go. Put your divots back, the rest will sort itself out." },
      },
      { "Du hast {m} gewonnen, und der Rasen steht noch. Für beides: alle Achtung.",
        "You won {m}, and the grass is still standing. Well done on both counts." },
      { "Gleichauf. Gerade wie eine gut gemähte Kante.", "All square. Straight as a well-mown edge." },
      { "Ich habe {m} gewonnen, aber ich kenne hier auch jeden Hügel beim Vornamen. Das ist fast geschummelt.",
        "I won {m}, but then I'm on first-name terms with every hill here. It's almost cheating." },
      { "Und {b}! Das Grün hat sich auch gefreut.", "And {b}! The green was pleased as well." },
      { "Der Pokal gehört dir. Und danke, dass du so nett zum Rasen warst.",
        "The cup is yours. And thank you for being so kind to the grass." } },

    { "smilla",
      "wiebke",
      { "Morgens um sechs", "Six in the morning" },
      {
          { "Morgens um sechs gehört der See dem Reiher und mir. Er steht links, ich stehe rechts. Wer sich zuerst bewegt, muss mit "
            "dem Tag anfangen.",
            "At six in the morning the lake belongs to the heron and me. He stands on the left, I stand on the right. Whoever moves "
            "first has to start the day." },
          { "Im Nebel höre ich den Ball eher, als ich ihn sehe. Ein leises Plopp heißt Grün, ein lautes heißt: den Reiher fragen. Er "
            "zeigt mit dem Schnabel, wenn er Lust hat.",
            "In the mist I hear the ball before I see it. A soft plop means green, a loud one means: ask the heron. He points with "
            "his beak, if he feels like it." },
          { "Wiebke hat gefragt, wie der Reiher heißt. Ich habe ihn angesehen, und er hat mich angesehen. Wir haben uns auf „Herr "
            "Reiher“ geeinigt.",
            "Wiebke asked what the heron is called. I looked at him, and he looked at me. We settled on \"Mister Heron\"." },
          { "Heute war kein Nebel, nur Sonne, und ich habe zum ersten Mal das andere Ufer gesehen. Es ist sehr schön dort. Der Reiher "
            "tat, als hätte er das längst erwähnt.",
            "No mist today, only sun, and I saw the far shore for the first time. It's lovely over there. The heron acted as if he "
            "had mentioned it long ago." },
          { "Auf meinem Abschlag lag heute eine Feder, grau und ganz leicht. Er stand links und sah woandershin. Da habe ich mich "
            "zuerst bewegt, freiwillig.",
            "There was a feather on my tee today, grey and very light. He stood on the left and looked the other way. So I moved "
            "first, of my own free will." },
      },
      {
          { "Ich bin Smilla. Sonst spiele ich, wenn alle noch schlafen, aber mit dir geht es auch.",
            "I'm Smilla. I usually play while everyone's asleep, but with you it's fine too." },
          { "Hallo du. Der Reiher lässt grüßen, also, er hat genickt.",
            "Hello you. The heron sends his regards, well, he nodded." },
          { "Hörst du das? Nichts. So fängt eine gute Runde an.",
            "Do you hear that? Nothing. That's how a good round begins." },
      },
      { "Du hast {m} gewonnen, ganz ohne Lärm. So mag ich das.",
        "You won {m}, without any fuss. That's how I like it." },
      { "Gleichauf, wie der See und sein Spiegelbild.", "All square, like the lake and its reflection." },
      { "Ich habe {m} gewonnen. Es gibt Tage, da hört der Ball zu.",
        "I won {m}. There are days when the ball listens." },
      { "Und {b}. Da habe ich die Luft angehalten.", "And {b}. I held my breath." },
      { "Dein Pokal glänzt wie der See um sechs. Ein größeres Lob habe ich nicht.",
        "Your cup shines like the lake at six. I have no higher praise." } },
};
constexpr int StoryCount = static_cast<int>( sizeof( Stories ) / sizeof( Stories[0] ) );

}   // namespace

const char *StoryLineS::text() const
{
    return L( m_de, m_en );
}

int storyTextCount()
{
    return StoryCount;
}

const RivalStoryS &storyText( int i )
{
    return Stories[std::clamp( i, 0, StoryCount - 1 )];
}

const RivalStoryS *storyTextOf( const char *id )
{
    for ( const RivalStoryS &s : Stories )
        if ( id && std::strcmp( s.m_id, id ) == 0 ) return &s;
    return nullptr;
}

}   // namespace evergreen
