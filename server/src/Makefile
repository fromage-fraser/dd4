CC      = gcc
PROF    =
DEBUG   = -gdwarf-2
NOCRYPT =
LINK    = -rdynamic
O_FLAGS = -O2

C_FLAGS = -std=gnu17 $(O_FLAGS) -pedantic-errors -Wall -Werror \
          $(DEBUG) $(PROF) $(NOCRYPT) -Dlinux -Dunix

C_FLAGS += -pthread

L_FLAGS = $(LINK) -Wl,--fatal-warnings $(DEBUG) $(PROF) -lcrypt -lm -lcrypto -ldl -pthread

H_FILES = merc.h protocol.h sound.h rng.h layout.h exploration.h save_files.h map_sync.h map_snapshot.h

O_FILES = act_comm.o act_info.o act_move.o act_obj.o eakos.o act_wiz.o gateway.o companion.o board.o comm.o const.o \
          healer.o hunt.o db.o layout.o fight.o gamble.o handler.o interp.o magic.o mob_commands.o \
          mob_prog.o save.o save_files.o exploration.o map_pilot.o map_sync.o map_snapshot.o special.o update.o quest.o trap.o skill.o sft.o table.o \
          deity.o tournament.o bot.o rng.o protocol.o mob.o write_json.o webgate.o \
          prereq_cache.o sound.o sound_const.o

dd4: $(O_FILES)
	-rm -f dd4
	$(CC) -o dd4 $(O_FILES) $(L_FLAGS)

new: $(O_FILES)
	-rm -f dd4.new
	$(CC) -o dd4.new $(O_FILES) $(L_FLAGS)

const.o: const.c pre_reqs/*.c $(H_FILES)

%.o: %.c merc.h protocol.h webgate.h sound.h rng.h layout.h exploration.h save_files.h map_sync.h map_snapshot.h Makefile
	$(CC) -c $(C_FLAGS) $<

clean:
	rm -f *.o dd4
