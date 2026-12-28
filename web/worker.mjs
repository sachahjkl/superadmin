import {createConnection} from "./connection.mjs";
import {mailbox} from "./mailbox.mjs";

let receive;
self.onmessage = ({data}) => {
    if (data.type === "start" && !receive) {
        const send = mailbox(data.memory, data.inbox);
        let entered = false;
        receive = createConnection(message => {
            try {
                send(message);
                const {type, code, data, id} = message.packet;
                if (type === "ready" && !entered) {
                    entered = true;
                    self.postMessage({type: "entered", origin: id});
                }
                if (type === "offline" && (code === 401 || code === 403)) {
                    self.postMessage({type: "refused", entered, reason: data});
                }
            } catch {
                self.postMessage("failed");
                self.close();
            }
        });
    }
    receive?.(data);
};
