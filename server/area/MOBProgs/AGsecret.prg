>greet_prog 100~
        mpecho 'Welcome to the Adventurer's Guild,' says the Secretary.
        mpecho She smiles warmly. 'What can I do for you?' ~

>speech_prog help quests quest task how where quest? task? mission~
        look $n
        if level($n) < 10
                say Try Suturb for a quest. Go north, then down twice.
                say Take a light with you. It's dark on the stairs!
                break
        endif
        if level($n) > 65
                say I'm afraid we have no missions posted for your level.
                break
        endif
        if level($n) < 26
                say I suggest you see Lord Kurbistraht to the north
        else
        if level($n) < 55
                say Saint Justinian will assist you, $n.
                mpecho She points to the room directly east from here.
        else
                mpecho 'Xiao Tsu handles our most experienced adventurers.
                mpecho Her office is south from here.'
        endif
        endif
~
|


