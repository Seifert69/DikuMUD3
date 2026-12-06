import discord
import os
import errno
import time
import asyncio
import sys
import traceback
import time


# See dispatcher.py for overall architecture
#
# https://discordpy.readthedocs.io/en/latest/intro.html
# 
# python3 -m pip install -U discord.py

whodata = ""
whotime = 0

def read_id(name, default, otherwise):
    """The id alone in the file name, next to discord.token; default without it"""
    try:
        with open(name, 'r') as f:
            return int(f.read().strip())
    except FileNotFoundError:
        return default
    except (ValueError, OSError) as e:
        print(name, 'must hold the id alone (' + str(e) + '):', otherwise)
        return default

# The message in the mudstatus channel the bot keeps the who list in: its id in discord.whomsg
# (make the message, copy its id). Without that file, Valhalla's.
whomsg_id = read_id('discord.whomsg', 802048971446157332, 'using Valhalla\'s')

# Who gets the game's direct messages ("discord dm <text>": agentalert in comm.zon, the helper
# agents' alerts): their Discord user id in discord.dmuser. Without that file they are dropped.
dmuser_id = read_id('discord.dmuser', None, 'no direct messages')

class MyClient(discord.Client):
    pipeMUD = None
    pipeDiscord = None

    def __init__(self, *args, **kwargs):
        # discord.py 2.x: the intents are required. The default set plus
        # message content, which is what lets the bridge read what people
        # type in the channel (a privileged intent: it must also be switched
        # on for the bot in the Discord developer portal).
        intents = discord.Intents.default()
        intents.message_content = True
        super().__init__(*args, intents=intents, **kwargs)
        self.pipeMUD = self.OpenPipeWONB('pipeMUD')
        self.pipeDiscord = self.OpenPipeRONB('pipeDiscord')

    async def setup_hook(self):
        # discord.py 2.x runs this once logged in, the first point at which
        # the event loop may be used (self.loop is not available in
        # __init__ any more). Not a thread: the library's loop calls the
        # listener, so it must not block.
        self.bg_task = self.loop.create_task(self.pipelistener())


    def OpenPipeRONB(self, fifoname):
        print('Opening RO connection to named pipe: ' + fifoname)
        try:
            os.mkfifo(fifoname, 0o555)
        except OSError as oe:
            if oe.errno != errno.EEXIST:
                print('Cannot open the pipe '+fifoname)
                raise
            else:
                print('Reusing pipe '+fifoname)

        print('Pipe has been accessed ' + fifoname)

        tmppipe = None
        while (tmppipe == None):
            try:
                tmppipe = os.open(fifoname, os.O_RDONLY | os.O_NONBLOCK)
            except OSError as ex:
                if ex.errno == errno.ENXIO:
                    print("Nobody is listening to " + fifoname + ". Pausing and retrying")
                else:
                    print("Exception", ex)
                time.sleep(1)

        print('Pipe has been opened: ' + fifoname)
        return tmppipe


    # write-only-non-blocking
    def OpenPipeWONB(self, fifoname):
        print('Opening named pipe WR ONLY: ' + fifoname)

        try:
            os.mkfifo(fifoname, 0o333)
        except OSError as oe:
            if oe.errno != errno.EEXIST:
                print('Cannot open the pipe '+fifoname)
                raise
            else:
                print('Reusing pipe '+fifoname)

        print('Pipe has been accessed ' + fifoname)

        tmppipe = None
        while (tmppipe == None):
            try:
                tmppipe = os.open(fifoname, os.O_WRONLY | os.O_NONBLOCK)
            except OSError as ex:
                if ex.errno == errno.ENXIO:
                    print("Nobody is listening to " + fifoname + ". Pausing and retrying")
                else:
                    print("Exception", ex)
                time.sleep(1)

        print('Pipe has been opened: ' + fifoname)
        return tmppipe


    #
    # When logged successfully into Discord
    #
    async def on_ready(self):
        #print('We have logged in as {0.user}'.format(client))
        print('Logged in to Discord as: ',  self.user.name, self.user.id)
        print('------')

        #
        # When I create this thread, it seems that it stops listening to messages 
        #
        #print("I'm still running, ya ya ya ")


    #
    # When receiving a chat from discord
    #
    async def on_message(self, message):
        if message.author == self.user:
            return
        if message.guild is None:  # a direct message to the bot (an answer to an alert): not for the MUD
            return

        mymsg = message.content
        mymsg = mymsg.replace("&", "&amp;")
        mymsg = mymsg.replace("<", "&lt;")
        mymsg = mymsg.replace(">", "&gt;")
        mymsg = mymsg.replace('"', "&quot;")
        mymsg = mymsg.replace("\r", "")
        mymsg = mymsg.replace("\n", "&&")  # Newline

        print("Message from Discord to the MUD-> [", mymsg, "]")

        # write the message received from Discord to pipeMUD so that
        # the MUD server receives it.
        #
        # display_name is the server nickname or global name players know;
        # since Discord's 2023 username change, name is the unique handle
        str = "discord " + message.channel.name + " @ @" + message.author.display_name + " says, '" + mymsg + "'"

        encmsg = str.encode()

        try:
            nBytes = os.write(self.pipeMUD, encmsg)
            print('Message of ', len(encmsg), ' bytes sent, wrote ', nBytes, ' bytes')
        except OSError as e:
            if e.errno == errno.EAGAIN:
                print('Warning: MUD pipe buffer full, message dropped')
            else:
                print('Error writing to MUD pipe:', e)
        except Exception:
            print("Exception: ", traceback.format_exc())
        #if message.content.startswith('$hello'):
        #    await message.channel.send('da robot replies Hello!')

    allChannels = {}
    
    def resolveChannel(self, channelname):
        print('Resolving channel name = ', channelname)
        if channelname in self.allChannels:
            return self.allChannels[channelname] 

        channel = discord.utils.get(self.get_all_channels(), name=channelname)
        if channel == None:
            if "mud" in self.allChannels:
                channel = self.allChannels['mud']
        else:
            self.allChannels[channelname] = channel
            print('Resolved new channel ', channelname)

        return channel


    async def editWho(self, w, l):
        global whodata
        global whotime

        # If less than 15 seconds since last who update, defer
        #
        tnow = int( time.time() )
        if tnow-whotime < 15:
            whodata = l
            print("editWho: Defer")
            return

        try:
            print("editWho: Sending")
            tmp = await w.edit(content=l)
            whotime = tnow
            whodata = ""
            print("editWho: Done")
        except discord.errors.Forbidden:
            print("editWho: No permission to edit message")
        except discord.errors.NotFound:
            print("editWho: Message not found")
        except discord.errors.HTTPException as e:
            print("editWho: HTTP error:", e)
        except Exception:
            print("editWho Exception: ", traceback.format_exc())
        return


    # Sends text to a channel or a person, cut to Discord's 2000 characters, and logs how it went
    async def sendLogged(self, target, text, what):
        try:
            message = await target.send(text[:2000])
            print('Sent', what, 'as message id =', message.id)
        except discord.errors.HTTPException as e:  # Forbidden (no permission) too
            print('Error sending', what + ':', e)
        except Exception:
            print("Exception: ", traceback.format_exc())

    #
    # Listens to the named pipeDiscord for chat channel from MUD dispatcher
    #
    async def pipelistener(self):
        await self.wait_until_ready()

        print('pipeListener running')

        global whodata

        if self.resolveChannel('mud') == None:
            print('Cant find the default channel (MUD).')
            sys.exit(1)

        if self.resolveChannel('mudstatus') == None:
            print('Cant find the mudstatus channel.')
            sys.exit(1)

        if self.resolveChannel('builder') == None:
            print('Cant find the builder channel.')

        print("Getting my whomsg to pin and alter")
        try:
            whomsg = await self.resolveChannel('mudstatus').fetch_message(whomsg_id)
            if whomsg == None:
                print('Cant find the mudstatus channel message with ID', whomsg_id, '- make one and put its ID in discord.whomsg')
                sys.exit(1)
        except discord.errors.NotFound:
            print('Cant find the mudstatus channel message with ID', whomsg_id, '- make one and put its ID in discord.whomsg')
            sys.exit(1)
        except discord.errors.Forbidden:
            print('No permission to access the mudstatus channel message with ID', whomsg_id)
            sys.exit(1)
        except Exception as e:
            print('Error fetching whomsg:', e)
            sys.exit(1)

        print("Got whomsg and ready to begin")
        # WORKS whomsg = discord.utils.get(await self.resolveChannel('mudstatus').history(limit=100).flatten())
        # print("Message has this content: ", whomsg.content)
        # WORKS await whomsg.edit(content="I just modified this message content")

        while not self.is_closed():
            grace = True
            result = []

            #await channel2.send("Quick test")
            #sys.exit(0)

            while (True):
                try:
                    line = os.read(self.pipeDiscord, 5000)
                    if not line:
                        break
                    else:
                        content = line.decode("utf-8", errors="replace")  # (a read may cut a character)
                        print('Debug: Got line: [', content, "]")
                        line = content.split("\n")
                        result.extend(line)
                except OSError as e:
                    if e.errno == 11:
                        if grace:
                            # grace period, first write to pipe might take some time
                            # further reads after opening the file are then successful
                            grace = False
                            await asyncio.sleep(1) # task runs every 1 seconds
                        else:
                            break
                    else:
                        print(e)
                        break

            if (result != []):
                for line in result:
                    if (line) and (line.strip()):
                        words = line.split(" ")
                        channel = None
                        print("Line = ", "["+line+"]")
                        if len(words) < 3 or not words[2]:  # a line a read cut in two: skip, don't end
                            print('Incomplete line skipped')
                            continue

                        if words[1] == "dm":  # to a person: no channel
                            if dmuser_id is None:
                                print('No discord.dmuser: direct message dropped')
                                continue
                            try:  # (a network error too: it must not end this listener)
                                user = self.get_user(dmuser_id) or await self.fetch_user(dmuser_id)
                            except Exception as e:
                                print("Cannot find the Discord user", dmuser_id, e)
                                continue
                            await self.sendLogged(user, line.split(' ', 2)[-1], 'a direct message')
                            continue

                        if words[2][0] == "#":
                            print('words[2][1:] = ', words[2][1:])
                            channel = self.resolveChannel(words[2][1:])
                        else:
                            channel = self.resolveChannel("mud")

                        if channel == None:
                            print('Impossible channel')
                            continue

                        if words[1] == "who":
                            line = line[14:]  # remove "<discord> who " 
                            line = line.replace('&&', '\n')
                            print('WHO update:\n', "["+line+"]")
                            try:
                                await self.editWho(whomsg, line)
                            except Exception:
                                print("Exception: ", traceback.format_exc())
                            print('Who update done.')

                        elif words[1] == "msg":
                            print('Msg Line = ', "["+line+"]")
                            await self.sendLogged(channel, line.split(' ', 3)[-1], 'to ' + channel.name)
                        else:
                            print("Unknown type ", words[1])
                            continue

            await asyncio.sleep(1) # task runs every 1 seconds
            if (whodata != ""):
                await self.editWho(whomsg, whodata)

        print('Pipe listener end')


token = open('discord.token', 'r').read()
if token == "":
    print('Discord Bot Token could not be loaded from dicord.token')
else:
    print('Discord Bot Token loaded, logging in')
    client = MyClient()
    client.run(token)
    print("Run has ended")
