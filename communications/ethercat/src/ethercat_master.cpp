#include <stdexcept>

#include "ethercat/ethercat_master.hpp"

void ethercat::EthercatMaster::initialize()
{
    master_ = ecrt_request_master(master_index_);
    if (master_ == nullptr) throw std::runtime_error("Failed to request master.");

    domain_ = ecrt_master_create_domain(master_);
    if (domain_ == nullptr) throw std::runtime_error("Failed to create domain.");
}

void ethercat::EthercatMaster::activate()
{
    if (ecrt_master_activate(master_)) throw std::runtime_error("Failed to activate master.");

    if (!(domain_pd_ = ecrt_domain_data(domain_))) throw std::runtime_error("Failed to get domain data.");
    active_ = true;
}

void ethercat::EthercatMaster::deactivate()
{
    if (ecrt_master_deactivate(master_)) throw std::runtime_error("Failed to deactivate master.");
    active_ = false;
}

void ethercat::EthercatMaster::transmit()
{
    if (ecrt_domain_queue(domain_)) throw std::runtime_error("Failed to queue datagrams.");

    if (ecrt_master_send(master_)) throw std::runtime_error("Failed to send datagrams.");
}

void ethercat::EthercatMaster::receive()
{
    if (ecrt_master_receive(master_)) throw std::runtime_error("Failed to receive frames.");

    if (ecrt_domain_process(domain_)) throw std::runtime_error("Failed to determine the states of the domain.");
}

void ethercat::EthercatMaster::apply_application_time(const timespec& time)
{
    const uint64_t nanoseconds =
        static_cast<uint64_t>(time.tv_sec) * 1000000000ULL + static_cast<uint64_t>(time.tv_nsec);
    ecrt_master_application_time(master_, nanoseconds);
}

void ethercat::EthercatMaster::save_clock()
{
    ecrt_master_sync_slave_clocks(master_);
}

ethercat::EthercatMasterStatus ethercat::EthercatMaster::status() const
{
    EthercatMasterStatus status{};
    status.master_active = active_ && master_ != nullptr;
    status.phase = status.master_active ? "operation" : "inactive";

    if (master_ != nullptr) {
        ec_master_state_t master_state{};
        if (ecrt_master_state(master_, &master_state) == 0) {
            status.link_up = master_state.link_up;
            status.slaves_responding = master_state.slaves_responding;
            status.al_states = master_state.al_states;
        }
    }

    if (domain_ != nullptr) {
        ec_domain_state_t domain_state{};
        if (ecrt_domain_state(domain_, &domain_state) == 0) {
            status.domain_working_counter = domain_state.working_counter;
            status.domain_wc_state = static_cast<uint8_t>(domain_state.wc_state);
        }
    }

    if (!status.master_active) {
        status.state_text = "EtherCAT master inactive";
    } else if (!status.link_up) {
        status.state_text = "EtherCAT link down";
    } else if (status.slaves_responding == 0) {
        status.state_text = "No responding EtherCAT slaves";
    } else if (status.domain_wc_state == EC_WC_COMPLETE) {
        status.state_text = "EtherCAT OK";
    } else if (status.domain_wc_state == EC_WC_INCOMPLETE) {
        status.state_text = "EtherCAT working counter incomplete";
    } else if (status.domain_wc_state == EC_WC_ZERO) {
        status.state_text = "EtherCAT working counter zero";
    } else {
        status.state_text = "EtherCAT state unknown";
    }

    return status;
}
