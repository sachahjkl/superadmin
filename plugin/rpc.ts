import { Rpc } from "@opencode/plugin/rpc"

export const Superadmin = Rpc.define({
  id: "superadmin",
  events: {},
  methods: {
    rooms: {
      input: { type: "object", properties: {}, additionalProperties: false },
      output: {
        type: "object",
        properties: {
          rooms: {
            type: "array",
            items: {
              type: "object",
              properties: {
                sessionID: { type: "string" },
                projectID: { type: "string" },
                slot: { type: "integer", minimum: 0 },
              },
              required: ["sessionID", "projectID", "slot"],
              additionalProperties: false,
            },
          },
        },
        required: ["rooms"],
        additionalProperties: false,
      },
    },
  },
})

export default Superadmin
